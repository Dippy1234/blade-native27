// Choosing the Micron at F12 is the choice: macOS starts by itself after three seconds. Any key returns to the firmware.
// Nothing has been changed until this returns 1.
static int countdown(System *st){
    Input *in=st->in;
    U (*pause)(U)=st->boot->slot[28];
    Key key;
    if(!in || !in->read || !pause || !st->out)return 0;
    for(int i=0;i<64 && !in->read(in,&key);i++);        // keys left from the F12 menu
    if(st->out->print(st->out,L"macOS starts in 3 seconds. Any key cancels.\r\n"))return 0;
    for(int i=0;i<60;i++){
        if(pause(50000))return 0;
        if(!in->read(in,&key))return 0;
    }
    return 1;
}
