#include <Uefi.h>
#include "fdt.h"
#include "build/tree.inc"
#include <Uefi.h>
#include "xsdt.h"
#include "build/firmware.inc"
static void put(UINT8 *p,UINT64 v,UINTN n){while(n--){*p++=v;v>>=8;}}
static void fix(UINT8 *p,UINTN n,UINTN k){
    p[k]=0;
    UINT8 sum=0;
    while(n)sum+=p[--n];
    p[k]=-sum;
}
int main(void){
    if(check_tree(tree,sizeof tree)!=EFI_SUCCESS)return 10;
    for(UINTN i=0;i<sizeof tree;i++)if(!EFI_ERROR(check_tree(tree,i)))return 11;
    tree[76]^=1;
    if(!EFI_ERROR(check_tree(tree,sizeof tree)))return 12;
    UINT8 r[36]={0},x[60]={0};
    UINT8 *tables[]={r,x,tAPIC,tGTDT,tFACP,tDSDT};
    EFI_MEMORY_DESCRIPTOR d[6]={0};
    NeoMap map={(UINT8*)d,sizeof d,sizeof d[0]};
    for(int i=0;i<6;i++){
        d[i].Type=EfiACPIReclaimMemory;
        d[i].PhysicalStart=(UINTN)tables[i]&~4095ULL;
        d[i].NumberOfPages=2;
    }
    put(r,0x2052545020445352ULL,8);
    r[15]=2;r[20]=36;put(r+24,(UINTN)x,8);
    fix(r,20,8);fix(r,36,32);
    put(x,SIGNATURE_32('X','S','D','T'),4);x[4]=60;
    for(int i=0;i<3;i++)put(x+36+8*i,(UINTN)tables[i+2],8);
    put(tFACP+140,(UINTN)tDSDT,8);
    fix(tFACP,sizeof tFACP,9);fix(x,60,9);
    if(inspect(&map,r)!=EFI_SUCCESS)return 1;
    tAPIC[45]=0;fix(tAPIC,sizeof tAPIC,9);
    if(inspect(&map,r)!=EFI_UNSUPPORTED)return 20;
    tAPIC[45]=82;fix(tAPIC,sizeof tAPIC,9);
    tGTDT[64]=17;fix(tGTDT,sizeof tGTDT,9);
    if(inspect(&map,r)!=EFI_UNSUPPORTED)return 21;
    tGTDT[64]=18;fix(tGTDT,sizeof tGTDT,9);
    tGTDT[9]^=1;
    if(inspect(&map,r)!=EFI_CRC_ERROR)return 2;
    tGTDT[9]^=1;
    put(x+36,MAX_UINT64-8,8);fix(x,60,9);
    if(inspect(&map,r)!=EFI_COMPROMISED_DATA)return 3;
    if(covered(&map,MAX_UINT64-8,36))return 4;
    map.stride=0;
    return covered(&map,(UINTN)r,36);
}
