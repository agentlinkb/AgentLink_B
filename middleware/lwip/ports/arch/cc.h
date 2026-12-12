#ifndef LWIP_ARCH_CC_H
#define LWIP_ARCH_CC_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef uint32_t sys_prot_t;

#ifndef LWIP_PROVIDE_ERRNO
#include <errno.h>
#endif

#define LWIP_TIMEVAL_PRIVATE 0
#include <sys/time.h>

#ifndef LWIP_RAND
#define LWIP_RAND() ((u32_t)rand())
#endif

#define LWIP_PLATFORM_DIAG(x)   do { printf x; } while(0)
#define LWIP_PLATFORM_ASSERT(x) do { printf("Assertion \"%s\" failed at line %d in %s\n", \
                                     x, __LINE__, __FILE__); } while(0)

#define LWIP_ERROR(message, expression, handler) do { if (!(expression)) { \
    printf(message "\n"); handler; }} while(0)

#endif /* LWIP_ARCH_CC_H */
