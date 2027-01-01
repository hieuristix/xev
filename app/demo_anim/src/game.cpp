#include <SDL3/SDL.h>
#include <atomic>
#include <filesystem>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <thread>

#include <xev/engine.h>
#include <xev/filesystem/fs.h>
#include <xev/filesystem/loose.h>
#include <xev/frame_context.h>
#include <xev/global_descriptor_set.h>
#include <xev/hot_exec.h>
#include <xev/io/gltf.h>
#include <xev/pipeline_manager.h>
#include <xev/renderer2D.h>
#include <xev/renderer3D.h>
#include <xev/resource_manager.h>
#include <xev/scene/scene.h>
#include <xev/scene/systems.h>
#include <xev/ui/font.h>
#include <xev/ui/imgui.h>
#include <xev/window.h>

#include "ecs.h"
#include "game.h"
#include "gui.h"

Game::Game() : m_running(true) {
  m_window = std::make_unique<xev::Window>("demo_anim", 800, 600);

  set_mouse_capture(false);

  const char* base = SDL_GetBasePath();

  std::filesystem::path basePath = base ? std::filesystem::path(base) / ".."
                                        : std::filesystem::current_path();

  m_assetsPath = basePath / "assets";

  m_engine = std::make_unique<xev::Engine>(m_window->get_native());
  m_engine->fileSys->mount(xev::LooseMount{m_assetsPath});

  m_renderer3D = std::make_unique<xev::Renderer3D>(*m_engine->pipelineManager);
  m_renderBuffers.alloc(*m_engine->resourceManager);
  m_renderer2D = std::make_unique<xev::Renderer2D>(
      *m_engine->pipelineManager, *m_engine->resourceManager,
      m_engine->frameContext->get_num_frames());

  m_font = std::make_unique<xev::Font>(
      *m_engine->resourceManager, *m_engine->hotExec, *m_engine->fileSys,
      "fonts/akkurat.bin", "fonts/akkurat.json");

  // use 1-arg bind so slot 0 is marked used in the descriptor free bitset
  m_font->bind(*m_engine->globalDescriptorSet);

  m_engine->add_ext<xev::Imgui>(m_window->get_native(),
                                m_engine->frameContext->get_num_frames());

  m_gui = std::make_unique<GUI>(static_cast<float>(m_window->width()),
                                static_cast<float>(m_window->height()),
                                *m_renderer2D, *m_font);
}

Game::~Game() {
  m_engine->wait_idle();
  m_renderBuffers.free(*m_engine->resourceManager);
  if (m_scene) {
    m_scene->destroy_gpu(*m_engine->resourceManager,
                         *m_engine->globalDescriptorSet);
  }
}

void Game::set_mouse_capture(bool captured) {
  m_isMouseCaptured = captured;
  SDL_SetWindowRelativeMouseMode(m_window->get_native(), m_isMouseCaptured);
}

void Game::handle_input(std::atomic<bool>& sceneReady) {
  uint64_t now = SDL_GetTicks();

  m_dt   = static_cast<float>(now - m_tick) / 1000.0f;
  m_tick = now;

  uint32_t mouseButtons = SDL_GetMouseState(&m_mouseX, &m_mouseY);

  m_isMouseDown = (mouseButtons & SDL_BUTTON_LMASK) != 0;

  // input handling
  SDL_Event event;
  auto& imgui = m_engine->get_ext<xev::Imgui>();
  while (SDL_PollEvent(&event)) {
    imgui.process_event(event);
    if (event.type == SDL_EVENT_QUIT) {
      m_running = false;
    }
    if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && m_window &&
        event.window.windowID == SDL_GetWindowID(m_window->get_native())) {
      m_running = false;
    }
    if (event.type == SDL_EVENT_KEY_DOWN) {
      if (event.key.key == SDLK_ESCAPE) {
        m_running = false;
      }
      if (event.key.key == SDLK_Q) {
        set_mouse_capture(!m_isMouseCaptured);
      }
      if (event.key.key == SDLK_0) {
        bool open = m_gui->toggle_debug();
        if (m_state == GameState::Gameplay) set_mouse_capture(!open);
      }
      if (event.key.key == SDLK_2 && m_state == GameState::Gameplay &&
          m_player) {
        auto& st = m_player.get<ecs::com::AnimStateComp>();
        st.state = ecs::com::AnimState::DANCING;
        if (st.animatorEntity.valid() && m_scene->actions.size() > 2) {
          auto& anim    = st.animatorEntity.get<xev::Animator>();
          anim.actionId = 2;
          anim.time     = 0.0f;
        }
      }
    }
    if (event.type == SDL_EVENT_MOUSE_MOTION && m_isMouseCaptured) {
      m_mouseRelX += event.motion.xrel;
      m_mouseRelY += event.motion.yrel;
    }
  }
}

void Game::render(std::atomic<bool>& sceneReady) {
  VkCommandBuffer cmdbuf = m_engine->frameContext->acquire_frame();
  if (cmdbuf == VK_NULL_HANDLE) return;

  const xev::Image& output_color =
      m_engine->frameContext->get_current_render_target();
  const xev::Image& output_depth =
      m_engine->frameContext->get_current_render_depth();

  m_taskGraph.clear();
  uint32_t colorId =
      m_taskGraph.track_image(output_color, {0.1f, 0.1f, 0.1f, 1.0f});
  uint32_t depthId = m_taskGraph.track_image(output_depth);

  auto check_scene = [&] {
    if (!m_sceneSynced && sceneReady.load(std::memory_order_acquire)) {
      m_scene->sync_gpu(*m_engine->resourceManager, *m_engine->hotExec,
                        *m_engine->globalDescriptorSet);
      m_scene->active_cam.set_aspect(m_window->get_aspect());
      m_sceneSynced = true;
    }
  };

  switch (m_state) {
    case GameState::Hauptmenu: {
      check_scene();
      m_gui->draw_hauptmenu(glm::vec2(m_mouseX, m_mouseY), m_isMouseDown,
                            m_state, m_running);
      break;
    }
    case GameState::Loading: {
      check_scene();
      if (!m_sceneSynced) m_gui->draw_loading_screen();
      break;
    }
    case GameState::Gameplay: {
      if (m_scene && m_sceneSynced) {
        const uint32_t frameIdx = m_engine->frameContext->get_current_index();
        m_renderBuffers.begin_frame(frameIdx);
        m_renderer3D->draw(m_taskGraph, colorId, depthId,
                           *m_engine->globalDescriptorSet, m_renderBuffers,
                           *m_scene, m_scene->active_cam, output_color.width,
                           output_color.height, frameIdx);
      }
      m_gui->draw_gameplay();
      break;
    }
  };

  m_renderer2D->draw(m_taskGraph, colorId, *m_engine->globalDescriptorSet,
                     output_color.width, output_color.height);
  m_gui->draw_debug(m_engine->get_ext<xev::Imgui>(), m_taskGraph, colorId,
                    m_scene.get());
  m_taskGraph.track_task({{colorId, xev::TaskResourceFlag::TRANSFER_SRC}}, {},
                         nullptr, true);

  m_taskGraph.compile(xev::TaskGraph::OptimizationFlag::ALL);
  m_taskGraph.dispatch(cmdbuf);

  m_engine->submit_and_show(cmdbuf, output_color);
}

void Game::run() {
  if (!m_running) return;

  m_scene = std::make_unique<xev::Scene>();
  std::atomic<bool> sceneReady{false};

  std::thread scene_loader([this, &sceneReady]() {
    std::string glbPath = "models/player_anim.glb";
    if (!std::filesystem::exists(m_assetsPath / glbPath)) {
      glbPath = "models/player.glb";
    }
    xev::io::load_gltf(*m_engine->fileSys, glbPath, *m_scene);
    sceneReady.store(true, std::memory_order_release);
  });

  while (m_running) {
    handle_input(sceneReady);

    switch (m_state) {
      case GameState::Gameplay: {
        ecs::Input input{SDL_GetKeyboardState(nullptr), m_mouseRelX,
                         m_mouseRelY};
        ecs::sys::control(*m_scene, input);
        ecs::sys::physics(*m_scene, m_physics, m_dt);
        ecs::sys::camera(*m_scene, m_scene->active_cam);
        ecs::sys::anim_state(*m_scene);
        xev::sys::update_transforms(*m_scene);
        xev::sys::update_animations(*m_scene, m_dt);
        break;
      }
      case GameState::Loading: {
        if (m_sceneSynced) {
          m_state = GameState::Gameplay;
          ecs::sys::init(*m_scene, m_physics, m_player);
          set_mouse_capture(true);
        }
        break;
      }
      default:
        break;
    }
    m_mouseRelX = 0.0f;
    m_mouseRelY = 0.0f;
    render(sceneReady);
  }

  if (scene_loader.joinable()) {
    scene_loader.join();
  }
}
