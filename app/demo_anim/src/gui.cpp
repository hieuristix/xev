#ifdef XEV_DEV
#include <imgui.h>
#include <xev/scene/scene.h>
#include <xev/ui/imgui.h>
#endif
#include <xev/logger.h>

#include "game.h"
#include "gui.h"

void GUI::draw_hauptmenu(glm::vec2 mousePos,
                         bool isMouseDown,
                         GameState& state,
                         bool& isRunning) {
  glm::vec3 btnColor{0.5, 0.5, 0.5};
  glm::vec3 btnColor2{1.0, 0.5, 0.5};
  layout.draw(mousePos, isMouseDown, [&] {
    layout.container(
        xev::ui::Element{
            .style = {.direction = xev::ui::Direction::Vertical,
                      .padding   = xev::Bound2(50.0f),
                      .gap       = 20.0f},
        },
        [&] {
          layout.text("Animation Demo", 2.0f);
          layout.button(
              "> Start Demo", 1.0f, btnColor,
              {
                  .sizing  = {.type = xev::ui::SizingType::Grow},
                  .padding = xev::Bound2(20.0f, 10.0f),
              },
              [&] { state = GameState::Loading; },
              [&](xev::ui::Element& el) { el.color = btnColor2; });
          layout.button(
              "> Quit", 1.0f, btnColor,
              {
                  .sizing  = {.type = xev::ui::SizingType::Grow},
                  .padding = xev::Bound2(20.0f, 10.0f),
              },
              [&] { isRunning = false; },
              [&](xev::ui::Element& el) { el.color = btnColor2; });
        });
  });
}

void GUI::draw_loading_screen() {
  layout.draw(glm::vec2(0.0f), false, [&] {
    layout.container(
        xev::ui::Element{
            .style = {.direction = xev::ui::Direction::Horizontal,
                      .padding   = xev::Bound2(200.0f),
                      .gap       = 20.0f},
        },
        [&] { layout.text("Loading...", 2.0f); });
  });
}

void GUI::draw_gameplay() {
  layout.draw(glm::vec2(0.0f), false, [&] {
    layout.container(
        xev::ui::Element{
            .style = {.direction = xev::ui::Direction::Horizontal,
                      .padding   = xev::Bound2(20.0f),
                      .gap       = 20.0f},
        },
        [&] { layout.text("Demo Anim (Single Player)", 1.0f); });
  });
}

#ifdef XEV_DEV
void GUI::draw_debug(xev::Imgui& imgui,
                     xev::TaskGraph& tGraph,
                     uint32_t colorId,
                     xev::Scene* scene) {
  if (!m_showDebug) return;
  imgui.draw(tGraph, colorId, [&] {
    ImGui::Begin("Debug");
    if (scene && ImGui::Checkbox("wireframe", &m_showWireframe)) {
      auto mode = m_showWireframe ? xev::WireframeMode::OVERLAY
                                  : xev::WireframeMode::NONE;
      for (auto [e, mr] : scene->view<xev::MeshRef>().each()) {
        mr.wireframe = mode;
      }
    }
    ImGui::End();
  });
}
#endif
