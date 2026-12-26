#pragma once
/* Observed Apple Device Tree ranges. No access beyond a declared window. */
struct wn_bar { unsigned long long base, size; };
struct wn_ans_hw {
    struct wn_bar nvmmu,nvme,sart;
    unsigned irq,sart_version,secure;
};
static inline int wn_bar_ok(struct wn_bar a,unsigned long long base,unsigned long long size){
    return a.base==base && a.size==size;
}
static inline int wn_ans_j700(const struct wn_ans_hw *h){
    return h && wn_bar_ok(h->nvmmu,0x38dcc0000ULL,0x60000) &&
        wn_bar_ok(h->nvme,0x3cdcc0000ULL,0x10000) &&
        wn_bar_ok(h->sart,0x38dc50000ULL,0xc000) &&
        h->irq==1039 && h->secure==1 && h->sart_version==3;
}
static inline int wn_reg32(struct wn_bar bar,unsigned off){
    return !(off&3) && bar.size>=4 && off<=bar.size-4 &&
        bar.base<=(~0ULL)-bar.size;
}
static inline int wn_ans_lsq(const struct wn_ans_hw *hw){
    return hw && wn_reg32(hw->nvme,0x24908) && wn_reg32(hw->nvme,0x2490c) &&
        wn_reg32(hw->nvme,0x24910);
}
