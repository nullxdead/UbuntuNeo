#pragma once
#include <stdint.h>
/* Little-endian ARM64. Host-side descriptors only. Caller owns tag reservation,
   address mapping, queue synchronization, and DMA lifetime. */
typedef struct { uint8_t sqe[64], tcb[128]; } AnsRequest;
typedef struct { uint64_t blocks; uint32_t blockBytes; } AnsNamespace;
enum AnsStatus { ANS_OK, ANS_INVALID, ANS_PENDING, ANS_OTHER, ANS_DEVICE_ERROR };
int ans_identify(AnsRequest *,uint32_t nsid,uint64_t dma);
int ans_parse_namespace(const uint8_t *,uint32_t len,AnsNamespace *);
int ans_read(AnsRequest *,const AnsNamespace *,uint32_t nsid,uint8_t tag,
             uint64_t lba,uint32_t count,uint64_t dma,uint32_t capacity);
int ans_completion(const uint8_t cqe[16],uint16_t queue,uint16_t cid,uint8_t phase,uint16_t *status);
