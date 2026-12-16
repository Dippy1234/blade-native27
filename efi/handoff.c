// Cross-compile the same builders used by the host rehearsal for the x64 EFI ABI.
#include "handoff.h"
int blade_prepare(boot_args *page,const Rehearsal *input,Tree *tree,const uint8_t *seed,uint32_t seed_size,const BladeIdentity *id){
 if(!page||!input||!tree||!tree->data||!seed)return 0;
 return make_tree(tree,seed,seed_size,id,input->art)&&make_args(page,input,tree);
}
