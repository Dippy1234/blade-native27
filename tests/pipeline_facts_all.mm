// tests/pipeline_facts_all.mm: what metal/pipeline_facts.h reads in many shaders (bitcode files), one line for each thing. Also makes the Metal objects.
#include "pipeline_facts.h"
#include <cstdio>
int main(int c, char **v) {
    for (int i = 1; i < c; i++) @autoreleasepool {
        NSData *d = [NSData dataWithContentsOfFile:@(v[i])];
        auto r = blade_pipeline::parse((const uint8_t *)d.bytes, d.length);
        printf("FILE %s %d\n", v[i], r.ok);
        const char *kinds[] = {"buffer", "texture", "sampler", "threadgroup"};
        for (auto &a : r.args) printf("%s\t%llu\t%d\t%s\n", kinds[(int)a.kind], (unsigned long long)a.index, a.active, a.name.c_str());
        NSArray *made = r.stage == blade_pipeline::Stage::Kernel ? bladeComputeFacts(d, nil).arguments : r.stage == blade_pipeline::Stage::Vertex
            ? bladeRenderFacts(d, nil, nil, nil, nil).vertexArguments : bladeRenderFacts(nil, nil, d, nil, nil).fragmentArguments;
        if (made.count != r.args.size()) printf("OBJECTS %lu\n", (unsigned long)made.count);
        for (MTLArgument *a in made) if (!a.description.length || a.bufferStructType.members.count > 100000) printf("ODD\n");
    }
}
