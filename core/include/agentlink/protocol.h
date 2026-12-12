#ifndef __AL_PROTOCOL_H__
#define __AL_PROTOCOL_H__

#include "agentlink.h"

#define AL_FRAME_MAGIC  0x5AA5
#define AL_MAX_PAYLOAD  1024

typedef struct {
    uint16_t magic;
    uint8_t  cmd;
    uint8_t  seq;
    uint16_t length;
    uint16_t checksum;
} __attribute__((packed)) al_frame_header_t;

#endif /* __AL_PROTOCOL_H__ */
