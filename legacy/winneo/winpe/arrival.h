#pragma once
/* Match the UEFI journal from this boot path, not just a drive label. */
static int arrival_match(const char *p,unsigned n){
    static const char head[]="WNUSED2\n";
    static const char tail[]="U07 calling StartImage 0x0000000000000000\r\n";
    if(n<sizeof(head)+sizeof(tail)-2)return 0;
    for(unsigned j=0;j<sizeof(head)-1;j++)if(p[j]!=head[j])return 0;
    for(unsigned j=0;j<sizeof(tail)-1;j++)if(p[n-(sizeof(tail)-1)+j]!=tail[j])return 0;
    return 1;
}
