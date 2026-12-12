/********************************** (C) COPYRIGHT *******************************
* File Name          : eth_driver.c
* Author             : WCH
* Version            : V1.0.0
* Date               : 2024/05/05
* Description        : eth program body.
*********************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for 
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/

#include "string.h"
#include <stdio.h>
#include "eth_driver.h"
#include "lwip/sys.h"

#define LOG(...)
#define LOGV(...)

/* [DBG] RX->ACK latency probe: tick of last frame arrival (set in ETH_ISR_Handler) */
volatile uint32_t g_eth_rx_last_tick = 0;

__attribute__((__aligned__(32))) ETH_DMADESCTypeDef DMARxDscrTab[ETH_RXBUFNB];       /* MAC receive descriptor, 4-byte aligned*/
__attribute__((__aligned__(32))) ETH_DMADESCTypeDef DMATxDscrTab[ETH_TXBUFNB];       /* MAC send descriptor, 4-byte aligned */

__attribute__((__aligned__(4))) uint8_t MACRxBuf[ETH_RXBUFNB*ETH_RX_BUF_SZE];
__attribute__((__aligned__(4))) uint8_t MACTxBuf[ETH_TXBUFNB*ETH_TX_BUF_SZE];



uint16_t gPHYAddress;
volatile uint32_t LocalTime;
volatile uint8_t PhyWaitNegotiationSuc = 0;
ETH_DMADESCTypeDef *pDMARxSet;
ETH_DMADESCTypeDef *pDMATxSet;

uint8_t ESDCheckCnt = 0;
volatile uint8_t LinkSta = 0;  //0:Link down 1:Link up
uint8_t LinkVaildFlag = 0;  //0:invalid 1:valid
uint8_t LinkProcessingStep = 0;
uint32_t LinkProcessingTime = 0;
uint32_t TaskExecutionTime = 0;
void ETH_LinkDownCfg(uint16_t phy_bsr);

/*********************************************************************
 * @fn      ETH_GetMacAddr
 *
 * @brief   Get the MAC address
 *
 * @return  none.
 */
void ETH_GetMacAddr( uint8_t *p )
{
    uint8_t i;
    uint8_t *macaddr=(uint8_t *)(ROM_CFG_USERADR_ID+5);

    for(i=0;i<6;i++)
    {
        *p = *macaddr;
        p++;
        macaddr--;
    }
}

/*********************************************************************
 * @fn      ETH_TimeUpdate
 *
 * @brief
 *
 * @return  none.
 */
void ETH_TimeUpdate( uint16_t timperiod )
{
    LocalTime += timperiod;
}

/*********************************************************************
 * @fn      ETH_QueryPhySta
 *
 * @brief   Query external PHY status
 *
 * @return  none.
 */

void ETH_QueryPhySta(void)
{
    if(PhyWaitNegotiationSuc)
    {
        ETH_PHYLink();
    }
}

/*********************************************************************
 * @fn      ETH_CheckPHYPN
 *
 * @brief   check PHY PN polarity
 *
 * @return  none.
 */
void ETH_CheckPHYPN(uint16_t time)
{
    u16 phy_stat;
    //check PHY PN
    if((LinkProcessingStep == 0)||(LocalTime >= LinkProcessingTime))
    {
        ETH_WritePHYRegister(gPHYAddress, PHY_PAG_SEL, PHY_REG_PAGE0 );
        phy_stat = ETH_ReadPHYRegister( gPHYAddress, PHY_STATUS);
        if(phy_stat & (1<<4))
        {
            if(LinkProcessingStep == 0)
            {
                LinkProcessingStep = 1;
                LinkProcessingTime = LocalTime + time;
            }
            else {
                LinkProcessingStep = 0;
                LinkProcessingTime = 0;
                phy_stat = ETH_ReadPHYRegister( gPHYAddress, PHY_ANER);
                if((time == 200) || ((phy_stat & 1) == 0))
                {
                    phy_stat = ETH_ReadPHYRegister( gPHYAddress, PHY_CONTROL1);
                    phy_stat |= 1;
                    ETH_WritePHYRegister(gPHYAddress, PHY_CONTROL1, phy_stat );
                }
            }
        }
        else {
            LinkProcessingStep = 0;
            LinkProcessingTime = 0;
        }
    }
}

/*********************************************************************
 * @fn      ETH_CheckLinkValid
 *
 * @brief   check whether Link is valid
 *
 * @return  none.
 */
void ETH_CheckLinkValid(void)
{
    uint16_t phy_stat, phy_bcr;

    if(LinkVaildFlag == 0)
    {
        phy_bcr = ETH_ReadPHYRegister( PHY_ADDRESS, PHY_BCR);
        if((phy_bcr & (1<<13)) == 0)   //Do nothing if Link mode is 10M.
        {
            LinkVaildFlag = 1;
            LinkProcessingTime = 0;
            return;
        }
        ETH_WritePHYRegister(gPHYAddress, PHY_PAG_SEL, 99 );
        phy_stat = ETH_ReadPHYRegister( gPHYAddress, 0x1b);
        if((phy_stat & (1<<2)) == 0)
        {
            LinkProcessingTime++;
            if(LinkProcessingTime == 5)
            {
                LinkProcessingTime = 0;
                phy_stat = ETH_ReadPHYRegister(gPHYAddress, PHY_BCR);
                ETH_WritePHYRegister(gPHYAddress, PHY_BCR, PHY_Reset );
                Delay_Us(100);
                ETH_WritePHYRegister(gPHYAddress, PHY_BCR, phy_stat );
                ETH_LinkDownCfg(0);
            }
        }
        else {
            LinkProcessingTime = 0;
        }
    }
}

/*********************************************************************
 * @fn      ETH_ESDExceptionHandling
 *
 * @brief   When the PHY is in an abnormal state during ESD testing, reset it.
 *
 * @return  none.
 */
void ETH_ESDExceptionHandling(void)
{
    uint16_t phy_val;
    ETH_WritePHYRegister( PHY_ADDRESS, PHY_PAG_SEL, 0x00 );
    phy_val= ETH_ReadPHYRegister( PHY_ADDRESS, 0x14 );
    if(phy_val)
    {
        ESDCheckCnt++;
        if(ESDCheckCnt == 6)
        {
            ESDCheckCnt = 0;
            phy_val = ETH_ReadPHYRegister(PHY_ADDRESS, PHY_BCR);
            ETH_WritePHYRegister(PHY_ADDRESS, PHY_BCR, PHY_Reset );
            Delay_Us(100);
            ETH_WritePHYRegister(PHY_ADDRESS, PHY_BCR, phy_val );
            ETH_LinkDownCfg(0);
        }
    }
    else {
            ESDCheckCnt = 0;
    }
}

/*********************************************************************
 * @fn      ETH_LinkProcessing
 *
 * @brief   process Link stage task
 *
 * @return  none.
 */
void ETH_LinkProcessing(void)
{
    u16 phy_bcr;

    if(LocalTime >= TaskExecutionTime)
    {
        TaskExecutionTime = LocalTime + 20;         //execution cycle:20ms
        if(LinkSta == 0)                            //Link down
        {
            phy_bcr = ETH_ReadPHYRegister( PHY_ADDRESS, PHY_BCR);
            if(phy_bcr & PHY_AutoNegotiation)       //auto-negotiation is enabled
            {
                ETH_CheckPHYPN(300);             //check PHY PN
            }
            else {                                  //auto-negotiation is disabled
                if((phy_bcr & (1<<13)) == 0)        // 10M
                {
                    ETH_CheckPHYPN(200);         //check PHY PN
                }
            }
        }
        else {                                      //Link up
            ETH_CheckLinkValid();                //check whether Link is valid
            ETH_ESDExceptionHandling();          //ESD Exception Handle
        }
    }
}

/*********************************************************************
 * @fn      ETH_PHY_MainTask
 *
 * @brief   library main task function
 *
 * @param   none.
 *
 * @return  none.
 */
void ETH_PHY_MainTask(void)
{
    LocalTime = sys_now();
    ETH_QueryPhySta();                   /* Query external PHY status */
    ETH_LinkProcessing();                /* process Link stage task */
}

/*********************************************************************
 * @fn      ETH_SetClock
 *
 * @brief   Set the Ethernet related clock
 *
 * @param   none.
 *
 * @return  none.
 */
void ETH_SetClock(void)
{
    RCC->CTLR |= 1<<26;
    uint32_t timeout = 5000000;
    while((RCC->CTLR & (1<<27)) == 0) {
        if (--timeout == 0) {
            break;
        }
    }
}

/*********************************************************************
 * @fn      ETH_LinkUpCfg
 *
 * @brief   When the PHY is connected, configure the relevant functions.
 *
 * @param   phy_bsr PHY Link status.
 *
 * @return  none.
 */
void ETH_LinkUpCfg(uint16_t phy_bsr)
{
    LOG("PHY Link UP Detected!");
    LOGV("MACCR before linkup: 0x%08lx", ETH->MACCR);
    uint16_t phy_stat;

    PHY_PARA_CFG();
    LinkSta = 1;
    LinkProcessingStep = 0;
    LinkProcessingTime = 0;
    PhyWaitNegotiationSuc = 0;

    /* Disable MAC transmission and reception to allow updating configuration flags */
    ETH->MACCR &= ~(ETH_MACCR_TE | ETH_MACCR_RE);

    ETH_WritePHYRegister(gPHYAddress, PHY_PAG_SEL, PHY_REG_PAGE0 );
    phy_stat = ETH_ReadPHYRegister( PHY_ADDRESS, PHY_STATUS );
    if(phy_stat & PHY_SPEED_100M_MODE)
    {
        if(phy_stat & PHY_FULL_DUPLEX_MODE)
        {
            ETH->MACCR |= ETH_Mode_FullDuplex;
            ETH->MACCR |= ETH_MACCR_CSD;
            LOG("Working in 100M Full-Duplex mode.");
        }
        else
        {
            ETH->MACCR &= ~ETH_Mode_FullDuplex;
            ETH->MACCR &= ~ETH_MACCR_CSD;
            LOG("Working in 100M Half-Duplex mode.");
        }
        ETH->MACCR &= ~(3<<14);
        ETH->MACCR |= ETH_Speed_100M;
    }
    else {
        if(phy_stat & PHY_FULL_DUPLEX_MODE)
        {
            ETH->MACCR |= ETH_Mode_FullDuplex;
            ETH->MACCR |= ETH_MACCR_CSD;
            LOG("Working in 10M Full-Duplex mode.");
        }
        else
        {
            ETH->MACCR &= ~ETH_Mode_FullDuplex;
            ETH->MACCR &= ~ETH_MACCR_CSD;
            LOG("Working in 10M Half-Duplex mode.");
        } 
        ETH->MACCR &= ~(3<<14); 
        ETH->MACCR |= ETH_Speed_10M;
    }

    LOGV("MACCR after linkup config: 0x%08lx", ETH->MACCR);
    ETH_Start( );
    LOGV("MACCR after ETH_Start: 0x%08lx", ETH->MACCR);

    ETH_LED_Link_Set(1);

    extern void lwip_phy_link_up(void);
    lwip_phy_link_up();
}

/*********************************************************************
 * @fn      ETH_LinkDownCfg
 *
 * @brief   When the PHY is disconnected, configure the relevant functions.
 *
 * @param   phy_bsr PHY Link status.
 *
 * @return  none.
 */
void ETH_LinkDownCfg(uint16_t phy_bsr)
{
    LOG("PHY Link DOWN Detected!");
    ETH_LED_Link_Set(0);
    extern void lwip_phy_link_down(void);
    lwip_phy_link_down();
    LinkSta = 0;
    LinkVaildFlag = 0;
    LinkProcessingTime = 0;
}

/*********************************************************************
 * @fn      ETH_PHYLink
 *
 * @brief   Configure MAC parameters after the PHY Link is successful.
 *
 * @param   none.
 *
 * @return  none.
 */
void ETH_PHYLink( void )
{
    u32 phy_bsr, phy_anlpar, phy_bcr;

    phy_bsr = ETH_ReadPHYRegister( PHY_ADDRESS, PHY_BSR );
    phy_anlpar = ETH_ReadPHYRegister( PHY_ADDRESS, PHY_ANLPAR);
    phy_bcr = ETH_ReadPHYRegister( gPHYAddress, PHY_BCR);

    if(phy_bsr & PHY_Linked_Status)   //LinkUp
    {
        if(phy_bcr & PHY_AutoNegotiation)
        {
            if(phy_anlpar == 0)
            {
                ETH_LinkUpCfg(phy_bsr);
            }
            else {
                if(phy_bsr & PHY_AutoNego_Complete)
                {
                    ETH_LinkUpCfg(phy_bsr);
                }
                else{
                    PhyWaitNegotiationSuc = 1;
                }
            }
        }
        else {
            ETH_LinkUpCfg(phy_bsr);
        }
    }
    else {                              //LinkDown
        /*Link down*/
        ETH_LinkDownCfg(phy_bsr);
    }
    ETH_WritePHYRegister(gPHYAddress, PHY_PAG_SEL, PHY_REG_PAGE0 );
    ETH_ReadPHYRegister( gPHYAddress, PHY_INTERRUPT_IND);   /* Clear the Interrupt status */
}

/*********************************************************************
 * @fn      PHY_InterruptInit
 *
 * @brief   Configure PHY interrupt function
 *
 * @param   none.
 *
 * @return  none.
 */
void PHY_InterruptInit(void)
{
    uint16_t RegValue;

    ETH_WritePHYRegister(gPHYAddress, PHY_PAG_SEL, PHY_REG_PAGE7 );
    /* Configure interrupt function */
    RegValue = ETH_ReadPHYRegister(gPHYAddress, PHY_INTERRUPT_MASK);
    RegValue |= 0x01 << 13;
    ETH_WritePHYRegister(gPHYAddress, PHY_INTERRUPT_MASK, RegValue );
    /* Clear the Interrupt status */
    ETH_WritePHYRegister(gPHYAddress, PHY_PAG_SEL, PHY_REG_PAGE0 );
    ETH_ReadPHYRegister( gPHYAddress, PHY_INTERRUPT_IND);
}

/*********************************************************************
 * @fn      ETH_LED_Init / ETH_LED_Link_Set / ETH_LED_Act_Pulse / ETH_LED_Poll
 *
 * @brief   Ethernet LED software control (PB13: Link, PC6: ACT)
 *          Hardware: Anode pullup to 3.3V, Cathode to MCU Pin -> LOW = ON, HIGH = OFF
 */
static volatile uint32_t g_eth_act_off_tick = 0;

void ETH_LED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_HB2PeriphClockCmd(RCC_HB2Periph_GPIOB | RCC_HB2Periph_GPIOC, ENABLE);

    /* PB13 - Link LED (默认 HIGH 熄灭) */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_Very_High;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    GPIO_SetBits(GPIOB, GPIO_Pin_13);

    /* PC6 - ACT LED (默认 HIGH 熄灭) */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_Very_High;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    GPIO_SetBits(GPIOC, GPIO_Pin_6);
}

void ETH_LED_Link_Set(uint8_t link_up)
{
    if (link_up) {
        GPIO_ResetBits(GPIOB, GPIO_Pin_13); /* 点亮 Link LED */
    } else {
        GPIO_SetBits(GPIOB, GPIO_Pin_13);   /* 熄灭 Link LED */
    }
}

void ETH_LED_Act_Pulse(void)
{
    /* 点亮 ACT LED，并延后 50ms 熄灭 */
    GPIO_ResetBits(GPIOC, GPIO_Pin_6);
    g_eth_act_off_tick = sys_now() + 50;
}

void ETH_LED_Poll(void)
{
    if (g_eth_act_off_tick != 0) {
        if (sys_now() >= g_eth_act_off_tick) {
            GPIO_SetBits(GPIOC, GPIO_Pin_6); /* 延时到期，熄灭 ACT LED */
            g_eth_act_off_tick = 0;
        }
    }
}

/*********************************************************************
 * @fn      PHY_LEDCfg
 *
 * @brief   Configure PHY LED function (called by ETH_Init)
 */
void PHY_LEDCfg(void)
{
    ETH_LED_Init();
}

/*********************************************************************
 * @fn      ETH_RegInit
 *
 * @brief   ETH register initialization.
 *
 * @param   ETH_InitStruct:initialization struct.
 *          PHYAddress:PHY address.
 *
 * @return  Initialization status.
 */
uint32_t ETH_RegInit( ETH_InitTypeDef* ETH_InitStruct, uint16_t PHYAddress )
{
    uint16_t tmpreg = 0;
    /* Set the SMI interface clock, set as the main frequency divided by 42  */
    ETH->MACMIIAR = (uint32_t)ETH_MACMIIAR_CR_Div42;

    /* Configure DMA Bus Mode Register (DMABMR) to enable 32Beat burst and Address-Aligned beats */
    ETH->DMABMR = ETH_DMABMR_AAB | ETH_DMABMR_USP | ETH_DMABMR_RDP_4Beat | ETH_DMABMR_PBL_4Beat;

    /*------------------------ MAC register configuration  -------------------------------------------*/
    ETH->MACCR = (uint32_t)(ETH_InitStruct->ETH_Watchdog |
                  ETH_InitStruct->ETH_Jabber |
                  ETH_InitStruct->ETH_InterFrameGap |
                  ETH_InitStruct->ETH_ChecksumOffload |
                  ETH_InitStruct->ETH_AutomaticPadCRCStrip |
                  ETH_InitStruct->ETH_LoopbackMode);

    ETH->MACFFR = (uint32_t)(ETH_InitStruct->ETH_ReceiveAll |
                          ETH_InitStruct->ETH_SourceAddrFilter |
                          ETH_InitStruct->ETH_PassControlFrames |
                          ETH_InitStruct->ETH_BroadcastFramesReception |
                          ETH_InitStruct->ETH_DestinationAddrFilter |
                          ETH_InitStruct->ETH_PromiscuousMode |
                          ETH_InitStruct->ETH_MulticastFramesFilter |
                          ETH_InitStruct->ETH_UnicastFramesFilter);

    ETH->MACHTHR = (uint32_t)ETH_InitStruct->ETH_HashTableHigh;
    ETH->MACHTLR = (uint32_t)ETH_InitStruct->ETH_HashTableLow;

    ETH->MACFCR = (uint32_t)((ETH_InitStruct->ETH_PauseTime << 16) |
                     ETH_InitStruct->ETH_UnicastPauseFrameDetect |
                     ETH_InitStruct->ETH_ReceiveFlowControl |
                     ETH_InitStruct->ETH_TransmitFlowControl);

    ETH->MACVLANTR = (uint32_t)(ETH_InitStruct->ETH_VLANTagComparison |
                               ETH_InitStruct->ETH_VLANTagIdentifier);

    ETH->DMAOMR = (uint32_t)(ETH_InitStruct->ETH_DropTCPIPChecksumErrorFrame |
                    ETH_InitStruct->ETH_TransmitStoreForward |
                    ETH_InitStruct->ETH_ForwardErrorFrames |
                    ETH_InitStruct->ETH_ForwardUndersizedGoodFrames);

    /* Reset the physical layer */
    tmpreg = ETH_ReadPHYRegister(PHYAddress, PHY_BCR);
    tmpreg |= PHY_Reset;
    ETH_WritePHYRegister(PHYAddress, PHY_BCR, tmpreg);
    return ETH_SUCCESS;
}

/*********************************************************************
 * @fn      ETH_Configuration
 *
 * @brief   Ethernet configure.
 *
 * @return  none
 */
void ETH_Configuration( uint8_t *macAddr )
{
    ETH_InitTypeDef ETH_InitStructure;
    uint16_t timeout = 10000;

    memset(&ETH_InitStructure, 0, sizeof(ETH_InitStructure));

    gPHYAddress = PHY_ADDRESS;

    /* Set the Ethernet related clock */
    LOGV("[ETH] ETH_SetClock()...");
    ETH_SetClock();
    LOGV("[ETH] ETH clock set (ready=%d)", (int)((RCC->CTLR & (1<<27)) != 0));

    /* Enable Ethernet MAC clock */
    LOGV("[ETH] Enabling ETH MAC peripheral clock...");
    RCC->HBPCENR |= 1<<14;
    Delay_Ms(1);

    /* Disable PHY Powerdown */
    LOGV("[ETH] Accessing ETH->MACPHYCR (0x%lx)", (unsigned long)ETH);
    ETH->MACPHYCR &= ~(1<<30);
    LOGV("[ETH] MACPHYCR write done (val=0x%lx)", (unsigned long)(ETH->MACPHYCR));

    /* Disable PHY Rstn */
    LOGV("[ETH] >>> About to set MACPHYCR bit31 (release PHY reset)...");
    ETH->MACPHYCR |= 1<<31;
    LOGV("[ETH] >>> MACPHYCR bit31 set done (val=0x%lx)", (unsigned long)(ETH->MACPHYCR));

    /* Reset ETHERNET on AHB Bus */
    // ETH_DeInit();

    /* Software reset */
    LOGV("[ETH] >>> About to call ETH_SoftwareReset()...");
    ETH_SoftwareReset();
    LOGV("[ETH] >>> ETH_SoftwareReset() returned");

    /* Wait for software reset */
    do{
        Delay_Us(10);
        if( !--timeout )  break;
    }while(ETH->DMABMR & ETH_DMABMR_SR);
    LOGV("[ETH] >>> Software reset wait done (timeout=%d, DMABMR=0x%lx)",
        (int)timeout, (unsigned long)ETH->DMABMR);

    /* ETHERNET Configuration */
    /*------------------------   MAC   -----------------------------------*/
    ETH_InitStructure.ETH_Watchdog = ETH_Watchdog_Enable;
    ETH_InitStructure.ETH_Jabber = ETH_Jabber_Enable;
    ETH_InitStructure.ETH_InterFrameGap = ETH_InterFrameGap_96Bit;
#if HARDWARE_CHECKSUM_CONFIG
    ETH_InitStructure.ETH_ChecksumOffload = ETH_ChecksumOffload_Enable;
#else
    ETH_InitStructure.ETH_ChecksumOffload = ETH_ChecksumOffload_Disable;
#endif
    ETH_InitStructure.ETH_AutomaticPadCRCStrip = ETH_AutomaticPadCRCStrip_Disable;
    ETH_InitStructure.ETH_LoopbackMode = ETH_LoopbackMode_Disable;

    /* Filter function configuration */
    ETH_InitStructure.ETH_ReceiveAll = ETH_ReceiveAll_Enable;
    ETH_InitStructure.ETH_PromiscuousMode = ETH_PromiscuousMode_Enable;
    ETH_InitStructure.ETH_BroadcastFramesReception = ETH_BroadcastFramesReception_Enable;
    ETH_InitStructure.ETH_MulticastFramesFilter = ETH_MulticastFramesFilter_Perfect;
    ETH_InitStructure.ETH_UnicastFramesFilter = ETH_UnicastFramesFilter_Perfect;
    ETH_InitStructure.ETH_PassControlFrames = ETH_PassControlFrames_BlockAll;
    ETH_InitStructure.ETH_DestinationAddrFilter = ETH_DestinationAddrFilter_Normal;
    ETH_InitStructure.ETH_SourceAddrFilter = ETH_SourceAddrFilter_Disable;

    ETH_InitStructure.ETH_HashTableHigh = 0x0;
    ETH_InitStructure.ETH_HashTableLow = 0x0;

    /* VLan function configuration */
    ETH_InitStructure.ETH_VLANTagComparison = ETH_VLANTagComparison_16Bit;
    ETH_InitStructure.ETH_VLANTagIdentifier = 0x0;

    /* Flow Control function configuration */
    ETH_InitStructure.ETH_PauseTime = 0x0;
    ETH_InitStructure.ETH_UnicastPauseFrameDetect = ETH_UnicastPauseFrameDetect_Disable;
    ETH_InitStructure.ETH_ReceiveFlowControl = ETH_ReceiveFlowControl_Disable;
    ETH_InitStructure.ETH_TransmitFlowControl = ETH_TransmitFlowControl_Disable;

    /*------------------------   DMA   -----------------------------------*/
    /* When we use the Checksum offload feature, we need to enable the Store and Forward mode:
    the store and forward guarantee that a whole frame is stored in the FIFO, so the MAC can insert/verify the checksum,
    if the checksum is OK the DMA can handle the frame otherwise the frame is dropped */
    ETH_InitStructure.ETH_DropTCPIPChecksumErrorFrame = ETH_DropTCPIPChecksumErrorFrame_Enable;
    ETH_InitStructure.ETH_TransmitStoreForward = ETH_TransmitStoreForward_Enable;
    ETH_InitStructure.ETH_ForwardErrorFrames = ETH_ForwardErrorFrames_Enable;
    ETH_InitStructure.ETH_ForwardUndersizedGoodFrames = ETH_ForwardUndersizedGoodFrames_Enable;
    /* Configure Ethernet */
    ETH_RegInit( &ETH_InitStructure, gPHYAddress );

    /* Configure MAC address */
    ETH->MACA0HR = (uint32_t)((macAddr[5]<<8) | macAddr[4]);
    ETH->MACA0LR = (uint32_t)(macAddr[0] | (macAddr[1]<<8) | (macAddr[2]<<16) | (macAddr[3]<<24));

    /* Mask the interrupt that Tx good frame count counter reaches half the maximum value */
    ETH->MMCTIMR = ETH_MMCTIMR_TGFM;
    /* Mask the interrupt that Rx good unicast frames counter reaches half the maximum value */
    /* Mask the interrupt that Rx crc error counter reaches half the maximum value */
    ETH->MMCRIMR = ETH_MMCRIMR_RGUFM | ETH_MMCRIMR_RFCEM;

    PHY_InterruptInit();

    ETH_DMAITConfig(ETH_DMA_IT_NIS |\
                ETH_DMA_IT_R |\
                ETH_DMA_IT_AIS |\
                ETH_DMA_IT_RBU |\
                ETH_DMA_IT_PHYSR,\
                ENABLE);
    LOGV("[ETH] >>> ETH_Configuration() completed successfully!");
}

/*********************************************************************
 * @fn      ETH_TxPktChainMode
 *
 * @brief   Ethernet sends data frames in chain mode.
 *
 * @param   len     Send data length
 *          pBuff   send buffer pointer
 *
 * @return  Send status.
 */
uint32_t ETH_TxPktChainMode(uint16_t len, uint32_t *pBuff )
{
    /* Check if the descriptor is owned by the ETHERNET DMA (when set) or CPU (when reset) */
    if((DMATxDescToSet->Status & ETH_DMATxDesc_OWN) != (u32)RESET)
    {
        /* Return ERROR: OWN bit set */
        return ETH_ERROR;
    }
    /* Setting the Frame Length: bits[12:0] */
    DMATxDescToSet->ControlBufferSize = (len & ETH_DMATxDesc_TBS1);
    DMATxDescToSet->Buffer1Addr = (uint32_t)pBuff;

    /* Clear old transmission status, preserve only TCH and IC */
    DMATxDescToSet->Status &= (ETH_DMATxDesc_TCH | ETH_DMATxDesc_IC);

    /* Setting the last segment and first segment bits (in this case a frame is transmitted in one descriptor) */
#if HARDWARE_CHECKSUM_CONFIG
    DMATxDescToSet->Status |= ETH_DMATxDesc_LS | ETH_DMATxDesc_FS | ETH_DMATxDesc_CIC_TCPUDPICMP_Full;
#else
    DMATxDescToSet->Status |= ETH_DMATxDesc_LS | ETH_DMATxDesc_FS;
#endif

    // /* Set Own bit of the Tx descriptor Status: gives the buffer back to ETHERNET DMA */
    DMATxDescToSet->Status |= ETH_DMATxDesc_OWN;

    /* Clear TBUS ETHERNET DMA flag */
    ETH->DMASR = ETH_DMASR_TBUS;
    /* Resume DMA transmission*/
    ETH->DMATPDR = 0;

    /* Update the ETHERNET DMA global Tx descriptor with next Tx descriptor */
    /* Chained Mode */
    /* Selects the next DMA Tx descriptor list for next buffer to send */
    DMATxDescToSet = (ETH_DMADESCTypeDef*) (DMATxDescToSet->Buffer2NextDescAddr);
    /* Return SUCCESS */
    return ETH_SUCCESS;
}

/*********************************************************************
 * @fn      ETH_ISR_Handler
 *
 * @brief   Ethernet Interrupt Service Routine
 *
 * @return  none
 */
void ETH_ISR_Handler(void)
{
    uint32_t intStat;

    intStat = ETH->DMASR;
    ETH->DMASR = intStat; /* Clear all pending interrupt flags immediately to prevent ISR storm */

    /* [DBG] ETH ISR activity trace: first 16 + every 1024th (is the ETH IRQ still alive after a hang?) */
    {
        static uint32_t s_eth_isr_n = 0U;
        s_eth_isr_n++;
        if ((s_eth_isr_n <= 16U) || ((s_eth_isr_n % 1024U) == 0U)) {
            LOGV("[ETH] isr#%lu st=0x%08lX", (unsigned long)s_eth_isr_n, (unsigned long)intStat);
        }
    }

    /* [DBG] RX->ACK latency probe: stamp frame arrival */
    if (intStat & ETH_DMA_FLAG_R)
    {
        g_eth_rx_last_tick = sys_now();
    }

    /* 无论 AIS 还是 NIS，只要出现接收完成(R)或接收缓冲耗尽(RBU)，均立即唤醒协议栈并恢复DMA */
    if (intStat & (ETH_DMA_FLAG_R | ETH_DMA_FLAG_RBU))
    {
        extern void lwip_eth_isr(void);
        lwip_eth_isr();

        if (intStat & ETH_DMA_FLAG_RBU)
        {
            ETH->DMARPDR = 0; /* 恢复 DMA RX 暂停状态 */
            /* [FIX] RBU means no free RX buffer: the flag re-sets within microseconds and
               would re-pend this IRQ at ~100k/s (CPU storm). Disable RBUIE until
               low_level_input() recycles a descriptor and re-enables it. lwip_eth_isr()
               above already woke the eth_input task, so recovery is guaranteed. */
            ETH->DMAIER &= ~(uint32_t)ETH_DMA_IT_RBU;
        }
    }

    if (intStat & ETH_DMA_FLAG_PHYSR)
    {
        ETH_PHYLink();
    }
}


/*********************************************************************
 * @fn      ETH_Init
 *
 * @brief   Ethernet initialization.
 *
 * @return  none
 */
void ETH_Init( uint8_t *macAddr )
{
    LOGV("[ETH] >>> ETH_Init() entry");
    ETH_Configuration( macAddr );
    LOGV("[ETH] >>> After ETH_Configuration, calling PHY_LEDCfg...");
    PHY_LEDCfg();
    LOGV("[ETH] >>> PHY_LEDCfg done, init DMA RX/TX desc...");
    ETH_DMARxDescChainInit(DMARxDscrTab, MACRxBuf, ETH_RXBUFNB);
    ETH_DMATxDescChainInit(DMATxDscrTab, MACTxBuf, ETH_TXBUFNB);
    LOGV("[ETH] >>> RX/TX desc init done");
    LOGV("[ETH] >>> ETH_Init() completed successfully!");
    pDMARxSet = DMARxDscrTab;
    pDMATxSet = DMATxDscrTab;
}



/******************************** endfile @ eth_driver ******************************/



