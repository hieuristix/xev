#pragma once
#include <xev/renderer2D.h>
#include <xev/ui/font.h>
#include <xev/ui/layout.h>

namespace xev {
struct Imgui;
struct Scene;
struct TaskGraph;
}  // namespace xev

enum struct GameState : uint8_t;

struct GUI {
  GUI(float screenW, float screenH, xev::Renderer2D& r2D_, xev::Font& font_)
      : layout(screenW, screenH, r2D_, font_) {}
  ~GUI() = default;

  void draw_hauptmenu(glm::vec2 mousePos,
                      bool isMouseDown,
                      GameState& state,
                      bool& isRunning);
  void draw_loading_screen();
  void draw_gameplay();

#ifdef XEV_DEV
  bool toggle_debug() { return m_showDebug = !m_showDebug; }
  void draw_debug(xev::Imgui& imgui,
                  xev::TaskGraph& tGraph,
                  uint32_t colorId,
                  xev::Scene* scene);
#else
  bool toggle_debug() { return false; }
  void draw_debug(xev::Imgui&, xev::TaskGraph&, uint32_t, xev::Scene*) {}
#endif

  xev::ui::Layout layout;

#ifdef XEV_DEV
 private:
  bool m_showDebug{false};
  bool m_showWireframe{false};
#endif
};
