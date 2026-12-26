#pragma once
/* J700 only. Offsets derived from the observed ADT and Asahi irq-apple-aic.c.
 * No writes, no reads of the destructive IACK register. */
struct neo_layout { unsigned count, limit, mask_set, mask_clear; };
static inline int neo_decode(unsigned cap, unsigned max, struct neo_layout *out)
{
    unsigned n=cap&65535, m=max&65535;
    if (((cap>>24)&15) || n<=1092 || n>m || m>4096 || (m&31))
        return -1;
    unsigned word_bytes=m/8;
    unsigned set=0x10000+4*m+2*word_bytes;
    if (set+3*word_bytes>0x10000+0x4a00) return -2;
    *out=(struct neo_layout){n,m,set,set+word_bytes};
    return 0;
}
static inline int neo_memory(unsigned long long base,unsigned long long size)
{
    const unsigned long long start=1ULL<<40,end=start+(8ULL<<30);
    return size && base>=start && base<end && size<=end-base;
}

/* Produce an offset and W1 bit for a validated route. This does not perform
 * the MMIO store. The first hardware build is strictly observational. */
#include "route.h"
static inline int neo_mask_plan(const struct neo_layout *l,unsigned spi,
                                int disable,unsigned *offset,unsigned *bit)
{
    int line=neo_line(spi);
    if(line<0 || (unsigned)line>=l->count || l->count>l->limit)return -1;
    unsigned bank=disable?l->mask_set:l->mask_clear;
    *offset=bank+4U*((unsigned)line>>5);
    *bit=1U<<(line&31);
    return 0;
}

/* One level-triggered console interrupt. The caller serializes each transition.
 * The event is supplied by the owner of IACK. No implicit read or unmask. */
struct neo_irq { unsigned pending, active; };
static inline int neo_event(struct neo_irq *q,const struct neo_layout *l,unsigned event)
{
    int id=neo_spi(event>>24,(event>>16)&255,event&65535);
    if(id<0 || (event&65535)>=l->count || l->count>l->limit)return -1;
    q->pending=(unsigned)id;
    return id;
}
/* GICv3 Group 1. 1023 means no eligible interrupt. */
static inline unsigned neo_ack(struct neo_irq *q,unsigned enabled,unsigned priority,unsigned pmr)
{
    if(!enabled || q->active || !q->pending || pmr>255 || priority>=pmr)return 1023;
    q->active=q->pending;
    q->pending=0;
    return q->active;
}
/* Call on deactivation (DIR in split EOI mode), not priority drop. */
static inline int neo_deactivate(struct neo_irq *q,const struct neo_layout *l,unsigned intid,
                                 unsigned *offset,unsigned *bit)
{
    if(!intid || intid!=q->active)return -1;
    if(!q->pending && neo_mask_plan(l,intid,0,offset,bit))return -1;
    q->active=0;
    return q->pending?0:1; /* 1: unmask plan valid */
}
