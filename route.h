#pragma once
/* Single J700 console route. Never alias other AIC lines onto guest SPIs. */
static inline int neo_spi(unsigned die, unsigned type, unsigned irq)
{
    return !die && type == 1 && irq == 1092 ? 64 : -1;
}
static inline int neo_line(unsigned intid)
{
    return intid == 64 ? 1092 : -1;
}
