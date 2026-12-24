// Metal Performance Shaders join shaders through -newLibraryWithDAG:functions:error:. Our driver left that to Apple's code until 2026-12-23, which crashed. Compiles only.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <objc/message.h>
@interface NSObject(X) -(NSString*)newDagStringWithGraphs:(id)g; -(id)newLibraryWithDAG:(id)d functions:(id)f error:(NSError**)e; @end
int main(void){@autoreleasepool{NSError*e=nil;id<MTLDevice>d=MTLCreateSystemDefaultDevice();if(!d){puts("no device");return 1;}
printf("device %s\n",d.name.UTF8String);
NSString*s=@"#include <metal_stdlib>\nusing namespace metal;\n[[stitchable]] float twice(float a){return a*2;}\n[[stitchable]] float plus(float a,float b){return a+b;}\n[[visible]] float whole(float a,float b);\nkernel void k(device float*o [[buffer(0)]],uint i [[thread_position_in_grid]]){o[i]=whole(i,1);}\n";
id<MTLLibrary>l=[d newLibraryWithSource:s options:nil error:&e];if(!l){printf("lib: %s\n",e.description.UTF8String);return 1;}
NSArray*f=@[[l newFunctionWithName:@"twice"],[l newFunctionWithName:@"plus"]];
MTLFunctionStitchingInputNode*a=[[MTLFunctionStitchingInputNode alloc]initWithArgumentIndex:0],*b=[[MTLFunctionStitchingInputNode alloc]initWithArgumentIndex:1];
MTLFunctionStitchingFunctionNode*t=[[MTLFunctionStitchingFunctionNode alloc]initWithName:@"twice" arguments:@[a] controlDependencies:@[]],*p=[[MTLFunctionStitchingFunctionNode alloc]initWithName:@"plus" arguments:@[t,b] controlDependencies:@[]];
MTLFunctionStitchingGraph*g=[[MTLFunctionStitchingGraph alloc]initWithFunctionName:@"whole" nodes:@[t] outputNode:p attributes:@[]];
NSString*dag=[(id)d newDagStringWithGraphs:@[g]];printf("dag %lu characters\n",dag.length);
id<MTLLibrary>r=[(id)d newLibraryWithDAG:dag functions:f error:&e];if(!r){printf("FAILED: %s\n",e.description.UTF8String);return 1;}
id<MTLFunction>w=[r newFunctionWithName:@"whole"];printf("stitched: %s, function %s\n",[r.functionNames.description stringByReplacingOccurrencesOfString:@"\n" withString:@""].UTF8String,w?"yes":"NO");
MTLComputePipelineDescriptor*c=[MTLComputePipelineDescriptor new];c.computeFunction=[l newFunctionWithName:@"k"];MTLLinkedFunctions*k=[MTLLinkedFunctions new];k.privateFunctions=@[w];c.linkedFunctions=k;
id q=[d newComputePipelineStateWithDescriptor:c options:0 reflection:nil error:&e];printf("pipeline: %s %s\n",q?"yes":"NO",q?"":e.description.UTF8String);return !q;}}
