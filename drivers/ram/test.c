#include "fat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    WnFat v;
    uint8_t bad[512]={0};
    if(mount_fat(&v,bad,512))return 1;
    if(argc<2)return 0;
    FILE *fp=fopen(argv[1],"rb");if(!fp)return 2;
    fseek(fp,0,SEEK_END);long bytes=ftell(fp);rewind(fp);
    uint8_t *p=malloc(bytes);
    if(!p||fread(p,1,bytes,fp)!=bytes||!mount_fat(&v,p,bytes))return 3;
    fclose(fp);
    WnEntry e,root={v.root,0,1};
    if(fat_open(&v,root,(const uint16_t*)u"\\..\\boot.wim",&e))return 4;
    for(int i=2;i<argc;i++){
        uint16_t path[256];unsigned j=0;
        for(;argv[i][j]&&j<255;j++)path[j]=argv[i][j]=='/'?'\\':argv[i][j];
        path[j]=0;
        if(!fat_open(&v,root,path,&e))return 5;
        fp=fopen(argv[i],"rb");if(!fp)return 6;
        uint8_t data[32767],expected[32767];WnCursor cursor={0};
        for(unsigned pos=0;pos<e.size;){
            unsigned n=e.size-pos;if(n>sizeof data)n=sizeof data;
            if(!fat_read(&v,e,&cursor,pos,data,n)||fread(expected,1,n,fp)!=n||memcmp(data,expected,n))return 7;
            pos+=n;
        }
        if(fgetc(fp)!=EOF || !fat_read(&v,e,&cursor,0,data,1) || fat_read(&v,e,&cursor,e.size,data,1))return 8;
        fclose(fp);printf("matched %s %u bytes\n",argv[i],e.size);
    }
    free(p);return 0;
}
