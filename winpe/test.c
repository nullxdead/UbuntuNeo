#include "arrival.h"
#include <assert.h>
int main(void){
    char ok[]="WNUSED2\nU00 test\r\nU07 calling StartImage 0x0000000000000000\r\n";
    assert(arrival_match(ok,sizeof ok-1));
    for(unsigned i=0;i<sizeof ok-1;i++)assert(!arrival_match(ok,i));
    assert(!arrival_match(ok,sizeof ok));
    ok[0]='?';
    assert(!arrival_match(ok,sizeof ok-1));
}
