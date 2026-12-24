#include "pipeline_facts.h"
#include <cstdio>

static const char *stageStr(blade_pipeline::Stage s) {
    switch (s) {
        case blade_pipeline::Stage::Vertex: return "vertex";
        case blade_pipeline::Stage::Fragment: return "fragment";
        case blade_pipeline::Stage::Kernel: return "kernel";
        case blade_pipeline::Stage::Object: return "object";
        case blade_pipeline::Stage::Mesh: return "mesh";
        default: return "unknown";
    }
}

static const char *kindStr(blade_pipeline::ArgKind k) {
    switch (k) {
        case blade_pipeline::ArgKind::Buffer: return "buffer";
        case blade_pipeline::ArgKind::Texture: return "texture";
        case blade_pipeline::ArgKind::Sampler: return "sampler";
        case blade_pipeline::ArgKind::Threadgroup: return "threadgroup";
    }
    return "?";
}

static const char *accStr(blade_pipeline::Access a) {
    switch (a) {
        case blade_pipeline::Access::ReadOnly: return "ro";
        case blade_pipeline::Access::ReadWrite: return "rw";
        case blade_pipeline::Access::WriteOnly: return "wo";
    }
    return "?";
}

static void printMembers(const std::vector<blade_pipeline::Member> &ms, int indent) {
    for (const auto &m : ms) {
        std::printf("%*s+%llu size=%llu arr=%llu type=%s name=%s\n", indent, "",
                    (unsigned long long)m.offset, (unsigned long long)m.size,
                    (unsigned long long)m.arrayLength, m.typeName.c_str(), m.name.c_str());
        if (!m.members.empty()) printMembers(m.members, indent + 2);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <bitcode_or_wrapper> [function_name]\n", argv[0]);
        return 1;
    }
    @autoreleasepool {
        NSString *path = [NSString stringWithUTF8String:argv[1]];
        NSData *data = [NSData dataWithContentsOfFile:path];
        if (!data) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
        std::string_view fn = argc >= 3 ? std::string_view(argv[2]) : std::string_view{};
        auto r = blade_pipeline::parse(static_cast<const uint8_t *>(data.bytes), data.length, fn);
        if (!r.ok) { std::fprintf(stderr, "parse failed\n"); return 2; }
        std::printf("entry: %s (%s), %zu args\n", r.functionName.c_str(), stageStr(r.stage), r.args.size());
        for (const auto &a : r.args) {
            std::printf("  %-11s idx=%llu count=%llu active=%d acc=%s size=%llu align=%llu tex=%d dt=%d depth=%d name=%s type=%s\n",
                        kindStr(a.kind), (unsigned long long)a.index, (unsigned long long)a.count,
                        a.active ? 1 : 0, accStr(a.access), (unsigned long long)a.dataSize,
                        (unsigned long long)a.alignment, static_cast<int>(a.textureType),
                        static_cast<int>(a.textureDataType), a.isDepth ? 1 : 0,
                        a.name.c_str(), a.typeName.c_str());
            if (!a.members.empty()) printMembers(a.members, 4);
        }

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        NSString *nsFn = argc >= 3 ? [NSString stringWithUTF8String:argv[2]] : nil;
        if (r.stage == blade_pipeline::Stage::Kernel) {
            MTLComputePipelineReflection *cr = bladeComputeFacts(data, nsFn);
            std::printf("objc compute: arguments=%lu bindings=%lu\n",
                        (unsigned long)cr.arguments.count, (unsigned long)cr.bindings.count);
        } else {
            MTLVertexDescriptor *vd = [MTLVertexDescriptor vertexDescriptor];
            vd.attributes[0].format = MTLVertexFormatFloat3;
            vd.attributes[0].bufferIndex = 30;
            vd.layouts[30].stride = 12;
            MTLRenderPipelineReflection *rr = (r.stage == blade_pipeline::Stage::Vertex)
                ? bladeRenderFacts(data, nsFn, nil, nil, vd)
                : bladeRenderFacts(nil, nil, data, nsFn, nil);
            NSArray<MTLArgument *> *list = (r.stage == blade_pipeline::Stage::Vertex) ? rr.vertexArguments : rr.fragmentArguments;
            std::printf("objc render: %lu arguments\n", (unsigned long)list.count);
            for (MTLArgument *a in list) {
                std::printf("  objc %-20s type=%lu idx=%lu active=%d arr=%lu texType=%lu\n",
                            a.name.UTF8String, (unsigned long)a.type, (unsigned long)a.index,
                            a.isActive ? 1 : 0, (unsigned long)a.arrayLength, (unsigned long)a.textureType);
            }
        }
#pragma clang diagnostic pop
    }
    return 0;
}
