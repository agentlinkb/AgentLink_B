#ifndef __AGENTLINK_H__
#define __AGENTLINK_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define AGENTLINK_SDK_VERSION_MAJOR 1
#define AGENTLINK_SDK_VERSION_MINOR 0
#define AGENTLINK_SDK_VERSION_PATCH 0

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    AL_OK = 0,
    AL_ERR_PARAM = -1,
    AL_ERR_TIMEOUT = -2,
    AL_ERR_BUSY = -3,
    AL_ERR_NO_MEM = -4,
} al_status_t;

al_status_t al_init(void);

#ifdef __cplusplus
}
#endif

#endif /* __AGENTLINK_H__ */
