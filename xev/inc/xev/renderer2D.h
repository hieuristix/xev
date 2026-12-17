#pragma once
#include <xev/color.h>
#include <xev/pipeline/raster.h>
#include <xev/volk.h>
#include <glm/glm.hpp>
#include <string>

namespace xev {

struct Font;
struct Image;
struct Buffer;
struct PipelineManager;
struct GlobalDescriptorSet;
struct TaskGraph;

struct Renderer2D {
  Renderer2D(PipelineManager& pipelineManager,
             ResourceManager& resourceManager,
             uint32_t numFrameInFlight);
  ~Renderer2D();

  void draw(TaskGraph& tGraph,
            uint32_t targetImageId,
            const GlobalDescriptorSet& descSet,
            uint32_t width,
            uint32_t height);
  void draw_text(const Font& font, std::string_view text, glm::mat3 transform);
  void draw_image(glm::mat3 transform, glm::vec4 uvBounds, uint32_t texID);
  void draw_rect(glm::mat3 transform, glm::vec3 color);

  static const uint32_t MAX_DRAW_CALLS = 1000;

 private:
  ResourceManager& m_resourceManager;
  PipelineManager& m_pipelineManager;
  pipe::Raster m_pipelineRaster;

  std::vector<Buffer> m_drawInfoBuffers;
  std::vector<pipe::Raster::DrawInfo> m_drawInfos;
};

}  // namespace xev
