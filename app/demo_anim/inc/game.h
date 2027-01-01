#pragma once
#include <atomic>
#include <filesystem>
#include <memory>

#include <xev/physics.h>
#include <xev/renderer3D.h>
#include <xev/scene/entity.h>
#include <xev/task_graph/task_graph.h>

namespace xev {
struct Window;
struct Engine;
struct Renderer2D;
struct Scene;
struct Font;
}  // namespace xev

struct GUI;

enum struct GameState : uint8_t {
  Hauptmenu,
  Gameplay,
  Loading,
};

struct Game {
  Game();
  ~Game();
  void run();
  void render(std::atomic<bool>& scene_ready);
  void handle_input(std::atomic<bool>& scene_ready);

 private:
  void set_mouse_capture(bool captured);

  bool m_running = true;

  uint64_t m_tick = 0;
  float m_dt      = 0.0f;

  std::filesystem::path m_assetsPath;

  bool m_isMouseCaptured = false;
  float m_mouseX         = 0.0f;
  float m_mouseY         = 0.0f;
  float m_mouseRelX      = 0.0f;
  float m_mouseRelY      = 0.0f;
  bool m_isMouseDown     = false;

  GameState m_state  = GameState::Hauptmenu;
  bool m_sceneSynced = false;
  xev::Physics m_physics;
  xev::Entity m_player;

  std::unique_ptr<xev::Window> m_window;
  std::unique_ptr<xev::Engine> m_engine;
  std::unique_ptr<xev::Renderer3D> m_renderer3D;
  xev::RenderBuffers m_renderBuffers;
  std::unique_ptr<xev::Renderer2D> m_renderer2D;
  xev::TaskGraph m_taskGraph;
  std::unique_ptr<xev::Scene> m_scene;
  std::unique_ptr<xev::Font> m_font;

  std::unique_ptr<GUI> m_gui;
};
