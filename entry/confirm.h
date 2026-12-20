typedef struct { W scan,unicode; } Key;
typedef struct { void *reset; U (*read)(void *,Key *); void *event; } Input;

__attribute__((unused)) static int confirm(System *st){
    Input *in=st->in;
    U (*wait)(U,void **,U *)=st->boot->slot[9];
    if(!in || !in->read || !in->event || !wait || !st->out)return 0;
    if(st->out->print(st->out,L"Blade entry test. Kernel will HALT. Type HALT to proceed, any other key cancels.\r\n"))return 0;
    for(const W *p=L"HALT";*p;p++){
        Key key;
        U index;
        if(wait(1,&in->event,&index) || index || in->read(in,&key) || key.unicode!=*p)return 0;
    }
    return 1;
}
