#include <xev/pipeline/skinning.h>
namespace xev {

void pipe::Skinning::dispatch(VkCommandBuffer cmdbuf,
                              std::span<const DispatchInfo> infos) {
  if (infos.empty()) return;
  vkCmdBindPipeline(cmdbuf, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);

  for (const auto& d : infos) {
    PushConst pc = {
        .boneTransforms = d.boneTransforms,
        .boneIndices = d.boneIndices,
        .boneWeights = d.boneWeights,
        .iVertBuf = d.iVertBuf,
        .oVertBuf = d.oVertBuf,
        .offset = d.offset,
        .maxThread = d.count,
    };

    vkCmdPushConstants(cmdbuf, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0,
                       sizeof(PushConst), &pc);
    uint32_t numGroup = (d.count + groupSize - 1) / groupSize;
    vkCmdDispatch(cmdbuf, numGroup, 1, 1);
  }
}

}  // namespace xev
