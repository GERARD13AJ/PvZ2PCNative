import unittest
from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[2]
MAIN_SOURCE = (PROJECT_ROOT / "pvz2native" / "src" / "main.c").read_text(
    encoding="utf-8"
)
TOOLKIT_SOURCE = (
    PROJECT_ROOT / "pvz2native" / "src" / "mods" / "sandbox_toolkit.cpp"
).read_text(encoding="utf-8")


class SandboxF8WiringTests(unittest.TestCase):
    def test_init_and_render_are_connected_to_runtime(self):
        self.assertIn(
            "pvz2_sandbox_toolkit_init(cfg->mod_menu, cfg->sandbox_data_dir)",
            MAIN_SOURCE,
        )
        self.assertIn("pvz2_sandbox_toolkit_set_userdata(cfg->userdata_dir)", MAIN_SOURCE)
        self.assertIn("pvz2_mod_menu_apply_pending(cfg->mod_menu, cfg->userdata_dir)", MAIN_SOURCE)
        apply_call = MAIN_SOURCE.index("pvz2_mod_menu_apply_pending(")
        session_start = MAIN_SOURCE.index("pvz2_session_start(")
        self.assertLess(apply_call, session_start)
        render = MAIN_SOURCE.index("pvz2_sandbox_toolkit_render(window,")
        swap = MAIN_SOURCE.index("SDL_GL_SwapWindow(window);", render)
        self.assertLess(render, swap)

    def test_both_event_pumps_use_the_shared_sdl_handler(self):
        self.assertEqual(MAIN_SOURCE.count("while (SDL_PollEvent(&event))"), 2)
        self.assertEqual(MAIN_SOURCE.count("handle_sdl_event(&event);"), 2)
        self.assertIn("pvz2_sandbox_toolkit_handle_event(e)", MAIN_SOURCE)

    def test_f8_toggle_checks_enabled_and_non_repeat_keydown(self):
        self.assertIn(
            "event->type == SDL_KEYDOWN && event->key.repeat == 0 &&\n"
            "        event->key.keysym.sym == SDLK_F8",
            TOOLKIT_SOURCE,
        )
        self.assertIn("if (!g_enabled)", TOOLKIT_SOURCE)
        self.assertIn("g_visible = !g_visible;", TOOLKIT_SOURCE)
        self.assertIn('g_visible ? "opened" : "closed"', TOOLKIT_SOURCE)

    def test_overlay_unbinds_and_restores_guest_shader_program(self):
        query = TOOLKIT_SOURCE.index("glGetIntegerv(GL_CURRENT_PROGRAM, &old_program)")
        unbind = TOOLKIT_SOURCE.index("glUseProgram(0);", query)
        restore = TOOLKIT_SOURCE.index("glUseProgram(static_cast<GLuint>(old_program));", unbind)
        self.assertLess(query, unbind)
        self.assertLess(unbind, restore)

    def test_overlay_restores_viewport_vao_and_framebuffers(self):
        self.assertIn("glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &old_vao)", TOOLKIT_SOURCE)
        self.assertIn("glBindVertexArray(0);", TOOLKIT_SOURCE)
        self.assertIn("glBindVertexArray(static_cast<GLuint>(old_vao));", TOOLKIT_SOURCE)
        self.assertIn("glGetIntegerv(GL_VIEWPORT, old_viewport)", TOOLKIT_SOURCE)
        self.assertIn("glViewport(old_viewport[0], old_viewport[1]", TOOLKIT_SOURCE)
        self.assertIn("glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(old_read_fbo))",
                      TOOLKIT_SOURCE)
        self.assertIn("glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(old_draw_fbo))",
                      TOOLKIT_SOURCE)

    def test_panel_has_six_pages(self):
        for label in (
            "RECURSOS",
            "GAMEPLAY",
            "HERRAMIENTAS",
            "DIAGNOSTICO",
            "CONFIGURACION",
            "WORLD KEYS",
        ):
            self.assertIn(f'"{label}"', TOOLKIT_SOURCE)
        self.assertIn("constexpr int kCategoryCount = 6;", TOOLKIT_SOURCE)
        self.assertIn("draw_worldkeys_page", TOOLKIT_SOURCE)

    def test_world_keys_page_uses_the_real_module(self):
        self.assertIn("pvz2_worldkeys_available()", TOOLKIT_SOURCE)
        self.assertIn("pvz2_worldkeys_keys_held()", TOOLKIT_SOURCE)
        self.assertIn("pvz2_worldkeys_claimed()", TOOLKIT_SOURCE)
        self.assertIn("pvz2_worldkeys_is_unlocked(worlds[i].id)", TOOLKIT_SOURCE)
        # Read only since the keys work on the game's own map, as in the original: the panel does not spend them.
        self.assertNotIn("pvz2_worldkeys_open_world(", TOOLKIT_SOURCE)
        self.assertNotIn("ABRIR (1 LLAVE)", TOOLKIT_SOURCE)
        self.assertIn("Las llaves se usan en el mapa de mundos", TOOLKIT_SOURCE)
        self.assertIn("USAR LLAVE", TOOLKIT_SOURCE)
        self.assertIn("RECURSOS DEL MOD MENU", TOOLKIT_SOURCE)
        self.assertIn("GAMEPLAY", TOOLKIT_SOURCE)
        self.assertIn("PVZ2 MOD MENU", TOOLKIT_SOURCE)
        self.assertIn("HERRAMIENTAS LOCALES", TOOLKIT_SOURCE)
        self.assertIn("DIAGNOSTICO DEL FRAME", TOOLKIT_SOURCE)
        self.assertIn("FUNCIONES INDEPENDIENTES", TOOLKIT_SOURCE)

    def test_gameplay_tools_are_real_and_resources_are_not_faked(self):
        for label in (
            "PENDIENTE",
            "SOLES INFINITOS",
            "PLANTAS INSTANTANEAS",
            "CERO SOLES DE COSTE",
            "SALTAR NIVEL",
            "PASAR DE UN GOLPE",
        ):
            self.assertIn(label, TOOLKIT_SOURCE)
        self.assertIn("pvz2_mod_menu_queue_resources", TOOLKIT_SOURCE)
        self.assertIn("PVZ2_MOD_MENU_RESOURCE_AMOUNT", TOOLKIT_SOURCE)
        self.assertIn("no es un infinito automatico", TOOLKIT_SOURCE)
        self.assertIn("pvz2_level_tools_skip_level()", TOOLKIT_SOURCE)
        self.assertNotIn("SOL ILIMITADO", TOOLKIT_SOURCE)
        self.assertNotIn("regalar", TOOLKIT_SOURCE.lower())

    def test_mouse_click_is_deferred_to_render_and_consumed_once(self):
        self.assertIn("g_pending_click = true;", TOOLKIT_SOURCE)
        self.assertIn("if (g_pending_click)", TOOLKIT_SOURCE)
        self.assertIn("g_pending_click = false;", TOOLKIT_SOURCE)
        self.assertIn("if (!contains(g_ui.click_x, g_ui.click_y", TOOLKIT_SOURCE)
        self.assertIn("g_ui.click = false;", TOOLKIT_SOURCE)
        self.assertIn("SDL_MOUSEBUTTONDOWN", TOOLKIT_SOURCE)
        self.assertIn("SDLK_ESCAPE", TOOLKIT_SOURCE)
        self.assertIn("g_swallow_escape_keyup = true;" , TOOLKIT_SOURCE)
        self.assertIn("event->type == SDL_KEYUP && event->key.keysym.sym == SDLK_ESCAPE",
                      TOOLKIT_SOURCE)

    def test_settings_are_persisted_per_profile(self):
        self.assertIn('"%s/sandbox_settings.ini"', TOOLKIT_SOURCE)
        self.assertIn("void save_settings()", TOOLKIT_SOURCE)
        self.assertIn("void load_settings()", TOOLKIT_SOURCE)
        for key in (
            "frame_history",
            "event_log",
            "screenshots",
            "escape_closes",
            "block_input",
        ):
            self.assertIn(f'"{key}"', TOOLKIT_SOURCE)
        self.assertIn("RESTAURAR VALORES PREDETERMINADOS", TOOLKIT_SOURCE)
        self.assertIn("Desactivar una funcion no borra capturas", TOOLKIT_SOURCE)

    def test_real_tools_exist(self):
        self.assertIn("request_capture", TOOLKIT_SOURCE)
        self.assertIn("export_frame_history_csv", TOOLKIT_SOURCE)
        self.assertIn("clear_frame_history", TOOLKIT_SOURCE)
        self.assertIn("sandbox_frame_intervals_%lld_%u.csv", TOOLKIT_SOURCE)
        self.assertIn("g_capture_requested = true;", TOOLKIT_SOURCE)
        self.assertIn("pvz2_sandbox_toolkit_capture_result", MAIN_SOURCE)

    def test_event_log_and_slow_frame_history(self):
        self.assertIn("sandbox_events.log", TOOLKIT_SOURCE)
        self.assertIn("FRAMES LENTOS (>16.7 MS)", TOOLKIT_SOURCE)
        self.assertIn("REGISTRO DE EVENTOS", TOOLKIT_SOURCE)
        self.assertIn("frame_interval_ms > 16.7", TOOLKIT_SOURCE)
        self.assertIn("entry.frame = g_current_frame;", TOOLKIT_SOURCE)


if __name__ == "__main__":
    unittest.main()
