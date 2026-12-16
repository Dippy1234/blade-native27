#include <assert.h>
#include <stdint.h>
#include "../entry/idt.h"
int main(void){
    uint64_t gates[64],handler=0xffffff8000383070ULL;
    struct BladeIdtr idtr={4096,0xffffff8000101000ULL};
    for(int i=0;i<64;i+=2){
        gates[i]=0x00388e0000083070ULL;
        gates[i+1]=0xffffff80;
    }
    uint64_t table=idtr.address;
    assert(gates_valid(&idtr,table,handler,gates));
    assert(!gates_valid(&idtr,table+4096,handler,gates));
    assert(!gates_valid(&idtr,table,handler+1,gates));
    for(int i=0;i<64;i++){
        gates[i]^=1;
        assert(!gates_valid(&idtr,table,handler,gates));
        gates[i]^=1;
    }
    idtr.limit=0;
    assert(!gates_valid(&idtr,table,handler,gates));
}
