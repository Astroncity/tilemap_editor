#include "state.h"

State state = {0};
static bool is_init = false;

void init_engine(const char* window_title) {
    is_init = true;

    state.world = ecs_init();
    state.screenWidth = 1920;
    state.screenHeight = 1080;
    state.mouse = malloc(sizeof(v2));
    state.screen = init_window(window_title);
    state.font = LoadFontEx("assets/fonts/spaceMono.ttf", 128, 0, 0);

    state.camera = (Camera2D){};
    state.camera.zoom = 1;

    ECS_IMPORT(state.world, Transform);
    ECS_IMPORT(state.world, Renderer);
}
