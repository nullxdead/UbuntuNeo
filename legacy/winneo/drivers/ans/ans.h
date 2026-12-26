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

/* Queue access is serialized by the future OS adapter. Each completion must
 * be copied from coherent memory after observing its phase with acquire order. */
typedef struct {
    uint64_t inflight,retiring;
    uint16_t head;
    uint8_t phase;
} AnsQueue;
void ans_init(AnsQueue *);
int ans_submit_read(AnsQueue *,AnsRequest *,const AnsNamespace *,uint32_t nsid,
                    uint64_t lba,uint32_t count,uint64_t dma,uint32_t capacity);
int ans_consume(AnsQueue *,const uint8_t cqe[16],uint8_t *tag,uint16_t *status);
int ans_retire(AnsQueue *,uint8_t tag);
typedef struct { uint64_t lba; uint32_t remaining,blockBytes; } AnsReadPlan;
int ans_scsi_read(AnsReadPlan *,const AnsNamespace *,const uint8_t *,unsigned,uint32_t);
int ans_next_page(AnsReadPlan *,uint64_t *,uint32_t *);
