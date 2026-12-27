/* Generated from macOS 27.2.1 (26B131): native (x86_64 cache) structs and enums whose
 * value representation differs from the arm64e cache's type of the same image and name: declared
 * differently by architecture (arm64-only Float16 cases and fields), or a multi-payload enum laid
 * out with an extra tag byte on x86_64 and with spare bits on arm64 (rule C would admit it).
 * {"x86_64 image UUID", type descriptor offset from the image header, change}: 's' fields or
 * case indices differ, 't' arm64 only adds trailing cases, 'p' the multi-payload layouts
 * differ. Sorted by UUID then offset. Types containing these are not listed.
 * The generator is not part of this repository. Stamp: include/hao/gen_stamp.h. Do not edit.
 */
#if HAO_GEN_FORMAT != 1
#error "archdiff_gen.inc is table format 1: include hao/gen_stamp.h first"
#endif
/* And 47 rows for the macOS of dyld_shared_cache_x86_64 it was made on, by tools/swift_tables.py of Blade Native 27. */
    {"077b97c2602636d082a8537cb4ec734d", 0x29f300, 'p'}, /* SwiftMLS.MLS.FramedContent.Content */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x3470f8, 's'}, /* TokenGeneration.Prompt.AttachmentContent */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x3474c8, 's'}, /* TokenGeneration.Prompt.Turn.Segment */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x347d68, 's'}, /* TokenGenerationCore.PromptTemplateInfo.RichVariableBinding.Component.Content */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x34a1dc, 's'}, /* TokenGenerationCore.(private).PromptEnvelope.AttachmentContentEnvelope */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x34a308, 't'}, /* TokenGenerationCore.(private).PromptTemplateInfoEnvelope.RichVariableBindingEnvelope.ComponentEnvelope.ContentEnvelope */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x34b118, 't'}, /* TokenGenerationCore.(private).PromptTemplateInfoEnvelope.RichVariableBindingEnvelope.ComponentEnvelope.ContentEnvelope.CodingKeys */
    {"098dadaebe0c3d9e915ea5744fe218cf", 0x34b284, 's'}, /* TokenGenerationCore.(private).PromptEnvelope.AttachmentContentEnvelope.CodingKeys */
    {"1311cfe100af3f38995daaacee1e97c1", 0x18bbef4, 'p'}, /* NewsFeed.FormatGroupBinding.Image */
    {"18a8d25af0f13119abb1d7515fa2e64a", 0x330ee0, 's'}, /* Charts._PrimitivePlottableKind.Storage */
    {"1aa24094469e3096b8960ac571078a29", 0x23df08, 's'}, /* NeuralNetworks.AttributeValue */
    {"201984241e2a3b47bf272d046150afd7", 0x508ad0, 's'}, /* Swift.Float16 */
    {"201984241e2a3b47bf272d046150afd7", 0x508b24, 's'}, /* Swift.Float80 */
    {"272ba401faf132c1bf5fe14c03cc7030", 0x53f7ec, 's'}, /* CoreML.MLSendableFeatureValue.Value */
    {"272ba401faf132c1bf5fe14c03cc7030", 0x54041c, 's'}, /* CoreML.MLComputeFunction.Argument.Storage */
    {"2ce18b5703b236c6883bcbc778b19042", 0x2a32ec, 's'}, /* __C.BSObjCType */
    {"3f038fc4598d3e8eaceb728d743219bc", 0x19d3b0, 's'}, /* PromptKit.Prompt.Component.Value */
    {"3f038fc4598d3e8eaceb728d743219bc", 0x19dd0c, 's'}, /* PromptKit.Prompt.Component.Value.(private).CodingKeys */
    {"3f038fc4598d3e8eaceb728d743219bc", 0x19e150, 's'}, /* PromptKit.Prompt.Component.ValueKind */
    {"485de3c379ba368ba07e677b463f0389", 0x863d4, 's'}, /* VectorSearch.AnyVector */
    {"485de3c379ba368ba07e677b463f0389", 0x86b28, 's'}, /* VectorSearch.VectorDatabaseDataType */
    {"485de3c379ba368ba07e677b463f0389", 0x86b4c, 's'}, /* VectorSearch.VectorDatabaseDataType.(private).CodingKeys */
    {"497b52945b593822b863ee7fbaf15621", 0x2404ec, 's'}, /* Speech.Embedding.EmbeddingEncodingType */
    {"4b92982e9f33342cb5390cf129e05ba9", 0xf29ae8, 'p'}, /* PhotosUICore.LemonadeShelfItem.BackingItem */
    {"4d45ffd20f863a3ba7a6535d614076af", 0xb84a0, 's'}, /* MorpheusExtensions.ProcessedImage */
    {"4d71b1560e7d3ae681fd370a0a138d63", 0x10ae728, 's'}, /* IntelligenceFlowPlannerSupport.ToolboxEmbeddingModel */
    {"5202d825ae0c38c1b271ba546d19ec1f", 0x198194, 's'}, /* PromptKit.Prompt.Component.Value */
    {"5202d825ae0c38c1b271ba546d19ec1f", 0x198af0, 's'}, /* PromptKit.Prompt.Component.Value.(private).CodingKeys */
    {"5202d825ae0c38c1b271ba546d19ec1f", 0x198f34, 's'}, /* PromptKit.Prompt.Component.ValueKind */
    {"54f671eeb22d3f02930c2cc027116e14", 0x507a10, 's'}, /* Swift.Float16 */
    {"54f671eeb22d3f02930c2cc027116e14", 0x507a64, 's'}, /* Swift.Float80 */
    {"55a2849ce9ed39fc92235efdece3c945", 0x125f54, 's'}, /* ComputationalGraph.Feature */
    {"55a2849ce9ed39fc92235efdece3c945", 0x125f70, 's'}, /* ComputationalGraph.Feature.DataType */
    {"55a2849ce9ed39fc92235efdece3c945", 0x125fb0, 's'}, /* ComputationalGraph.Feature.Errors */
    {"55a2849ce9ed39fc92235efdece3c945", 0x125fd4, 's'}, /* ComputationalGraph.Feature.DataType.(private).CodingKeys */
    {"55a2849ce9ed39fc92235efdece3c945", 0x12733c, 's'}, /* ComputationalGraph.(private).LazyValue */
    {"55a2849ce9ed39fc92235efdece3c945", 0x129068, 's'}, /* ComputationalGraph.Output.(private).Decoder */
    {"55a2849ce9ed39fc92235efdece3c945", 0x129098, 'p'}, /* ComputationalGraph.Output.Errors */
    {"5ca204583b603dff9916f3ee77571e68", 0x23c5a8, 's'}, /* NeuralNetworks.AttributeValue */
    {"83163a587cc83ce0afa940ad7a9a9f26", 0xd9eec, 's'}, /* VisualUnderstanding.Vector.DataType */
    {"845f968e84293d2d80e4fa1bbf3c7db5", 0x53edec, 's'}, /* CoreML.MLSendableFeatureValue.Value */
    {"845f968e84293d2d80e4fa1bbf3c7db5", 0x53fa1c, 's'}, /* CoreML.MLComputeFunction.Argument.Storage */
    {"8fbe99ad2eea3702a2ecf0ee8eda479b", 0x28e158, 's'}, /* ShaderGraph.ShaderGraph.Value */
    {"8fbe99ad2eea3702a2ecf0ee8eda479b", 0x28ef30, 's'}, /* ShaderGraph.ShaderModule.Literal */
    {"8fbe99ad2eea3702a2ecf0ee8eda479b", 0x28ef4c, 's'}, /* ShaderGraph.ShaderModule.Literal.Name */
    {"9d94d7aa603d3c51b24da95c28a4e496", 0xda3dc, 's'}, /* VisualUnderstanding.Vector.DataType */
    {"a0d2039edf4a3414884b30fc32d28d4b", 0x5fb2e4, 's'}, /* HybridSearch.EmbeddingResult.Vector */
    {"a0d2039edf4a3414884b30fc32d28d4b", 0x5fb628, 's'}, /* HybridSearch.EmbeddingResult.Vector.(private).CodingKeys */
    {"a535b59729e83e829663c56e949ffab9", 0x32e390, 's'}, /* Charts._PrimitivePlottableKind.Storage */
    {"a89a9d666bba3ae5a8deed9f257a989b", 0x22f480, 's'}, /* Speech.Embedding.EmbeddingEncodingType */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x3201b8, 's'}, /* TokenGeneration.Prompt.AttachmentContent */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x320588, 's'}, /* TokenGeneration.Prompt.Turn.Segment */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x320e28, 's'}, /* TokenGenerationCore.PromptTemplateInfo.RichVariableBinding.Component.Content */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x323234, 's'}, /* TokenGenerationCore.(private).PromptEnvelope.AttachmentContentEnvelope */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x323360, 't'}, /* TokenGenerationCore.(private).PromptTemplateInfoEnvelope.RichVariableBindingEnvelope.ComponentEnvelope.ContentEnvelope */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x324098, 't'}, /* TokenGenerationCore.(private).PromptTemplateInfoEnvelope.RichVariableBindingEnvelope.ComponentEnvelope.ContentEnvelope.CodingKeys */
    {"a99ba87d48ea3ae3b4cda197fecc6e07", 0x324204, 's'}, /* TokenGenerationCore.(private).PromptEnvelope.AttachmentContentEnvelope.CodingKeys */
    {"b13c71ad8da83b498aa18a75247d513c", 0x1f8dd0, 's'}, /* TokenGenerationInference.ProcessedImage */
    {"b562840c86943196b54d92e25bc632b7", 0xc03414, 'p'}, /* IMAP2Persistence.Event */
    {"b6e31184dd8931b980f2052c08b8a4e8", 0x287f58, 's'}, /* ShaderGraph.ShaderGraph.Value */
    {"b6e31184dd8931b980f2052c08b8a4e8", 0x288d30, 's'}, /* ShaderGraph.ShaderModule.Literal */
    {"b6e31184dd8931b980f2052c08b8a4e8", 0x288d4c, 's'}, /* ShaderGraph.ShaderModule.Literal.Name */
    {"b94fb8f41e833e7cb2f16481eab407f3", 0x32dce4, 's'}, /* Charts._PrimitivePlottableKind.Storage */
    {"c1169933b3a7365b9602bd630758418f", 0x85cd4, 's'}, /* VectorSearch.AnyVector */
    {"c1169933b3a7365b9602bd630758418f", 0x86428, 's'}, /* VectorSearch.VectorDatabaseDataType */
    {"c1169933b3a7365b9602bd630758418f", 0x8644c, 's'}, /* VectorSearch.VectorDatabaseDataType.(private).CodingKeys */
    {"c503ed28c00b343ab37b806edd3c25c4", 0xe0208, 't'}, /* SpeechEngine.ContextEmbeddingResult */
    {"c503ed28c00b343ab37b806edd3c25c4", 0xe2934, 's'}, /* SpeechEngine.InnerSpeechRecognizer.RequestParams */
    {"cc8b2ed6e36c31f386c8ae255af6ef8b", 0x32b164, 's'}, /* Charts._PrimitivePlottableKind.Storage */
    {"ce329ccec99933e1a31486900b7ef243", 0x2a326c, 's'}, /* __C.BSObjCType */
    {"cf3aea86b68f3bdc87e2968095d06e03", 0x15e10b0, 's'}, /* IntelligenceFlowPlannerSupport.ToolboxEmbeddingModel */
    {"d4b64cc8072e389ebd9fad371747cca1", 0x136c0, 's'}, /* SignalCompression.SignalSessionFormatType */
    {"d4b64cc8072e389ebd9fad371747cca1", 0x13730, 's'}, /* SignalCompression.SignalSessionFormatType.(private).CodingKeys */
    {"da18eeb16950325fa3040a3eba733fd4", 0xc3c80, 's'}, /* MorpheusExtensions.ProcessedImage */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x117bd4, 's'}, /* ComputationalGraph.Feature */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x117bf0, 's'}, /* ComputationalGraph.Feature.DataType */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x117c30, 's'}, /* ComputationalGraph.Feature.Errors */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x117c54, 's'}, /* ComputationalGraph.Feature.DataType.(private).CodingKeys */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x118f44, 't'}, /* ComputationalGraph.(private).LazyValue */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x11ab30, 's'}, /* ComputationalGraph.Output.(private).Decoder */
    {"df649c0e20ba3737acf6823cd32bdeae", 0x11ab60, 'p'}, /* ComputationalGraph.Output.Errors */
    {"e0427c88eaf93d69a61078fab4a97210", 0x128e664, 'p'}, /* NewsUI2.MagazineTodayFeedGroupConfigProcessor */
    {"e077be35873d3caa867bb54fcaed7e05", 0x5e1b58, 's'}, /* HybridSearch.EmbeddingResult.Vector */
    {"e077be35873d3caa867bb54fcaed7e05", 0x5e1e1c, 's'}, /* HybridSearch.EmbeddingResult.Vector.(private).CodingKeys */
    {"e248158662a037969f260ad3d6daeb63", 0x17cd560, 'p'}, /* NewsFeed.FormatGroupBinding.Image */
    {"e77015e3fbe137919d5200a85505bbf1", 0xdf7d0, 't'}, /* SpeechEngine.ContextEmbeddingResult */
    {"e77015e3fbe137919d5200a85505bbf1", 0xe1efc, 's'}, /* SpeechEngine.InnerSpeechRecognizer.RequestParams */
    {"eae9a14682cf3252b461573b346f919b", 0x13690, 's'}, /* SignalCompression.SignalSessionFormatType */
    {"eae9a14682cf3252b461573b346f919b", 0x13700, 's'}, /* SignalCompression.SignalSessionFormatType.(private).CodingKeys */
    {"fdde3e72cf2a3cbe993c4bb23902f068", 0x20d738, 's'}, /* TokenGenerationInference.ProcessedImage */
