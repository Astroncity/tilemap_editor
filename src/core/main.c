#include "flecs.h"
#include "render.h"
#include "state.h"
#include "transform.h"
#include "window.h"
#include <raylib.h>
#include <stdio.h>

#define CLAY_IMPLEMENTATION
#include "clay.h"
#include "clay_renderer_raylib.h"

#define TILESIZE 16

typedef struct Tilemap {
    usize capacity;
    usize count;
    v2* positions;
    char** textures;
    Texture2D* temp_ref;
} tilemap_t;

typedef struct Light {
    f32 strength;
    Vector2 pos;
    Vector3 color;
} Light;

const usize tileset_cap = 200;
usize tileset_count;
Texture2D tileset[200];
char* tileset_strings[200];

usize curr_tile;
tilemap_t tMap = {};

char** run_command(const char* command, usize* out_count) {
    FILE* fp = popen(command, "r");
    if (!fp) {
        perror("popen failed");
        return NULL;
    }

    char** results = malloc(sizeof(char*) * tileset_cap);
    if (!results) {
        perror("malloc failed");
        pclose(fp);
        return NULL;
    }

    char buffer[2048];
    usize count = 0;
    while (fgets(buffer, sizeof(buffer), fp)) {
        buffer[strcspn(buffer, "\n")] = '\0';

        results[count] = strdup(buffer);
        if (!results[count]) {
            perror("strdup failed");
            break;
        }
        count++;
        if (count >= tileset_cap) break;
    }

    pclose(fp);
    *out_count = count;
    return results;
}

void HandleClayErrors(Clay_ErrorData errorData) {
    printf("%s", errorData.errorText.chars);
}

static inline i32 round_down_to_nearest(i32 v, i32 n) {
    return v - (v % n); //
}

static inline v2 get_rounded_mouse(void) {
    const f32 fix = 1 / state.camera.zoom;
    v2 v = *state.mouse;
    v.x = (v.x - state.camera.offset.x) * fix;
    v.y = (v.y - state.camera.offset.y) * fix;
    return (v2){round_down_to_nearest(v.x, TILESIZE),
                round_down_to_nearest(v.y, TILESIZE)};
}

void clay_init(void) {

    uint64_t totalMemorySize = Clay_MinMemorySize();
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(
        totalMemorySize, malloc(totalMemorySize));

    Clay_Initialize(arena, (Clay_Dimensions){state.screenWidth, state.screenHeight},
                    (Clay_ErrorHandler){HandleClayErrors, NULL});
    Clay_SetMeasureTextFunction(Raylib_MeasureText, &state.font);
}

void handle_tile_button(Clay_ElementId a, Clay_PointerData b, intptr_t data) {
    if (!IsMouseButtonPressed(0)) {
        return;
    }
    (void)a;
    (void)b;
    curr_tile = (usize)data;
}

tilemap_t create_map(void) {
    usize c = 10;
    v2* pos = malloc(sizeof(v2) * c);
    char** tex = malloc(sizeof(char*) * c);
    Texture2D* ref = malloc(sizeof(Texture2D) * c);

    return (tilemap_t){
        c, 0, pos, tex, ref,
    };
}

void tileElement(usize tile_idx) {
    CLAY({.layout =
              {
                  .sizing = {CLAY_SIZING_FIXED(48), CLAY_SIZING_FIXED(48)},
                  .padding = CLAY_PADDING_ALL(4),
              },
          .cornerRadius = CLAY_CORNER_RADIUS(12),
          .backgroundColor = GRUV_DARK2}) {

        Clay_OnHover(handle_tile_button, tile_idx);
        CLAY({.layout = {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_GROW(0)}},
              .image = {&tileset[tile_idx]}}) {}
    }
}

void render_ghost(void) {
    v2 pos = get_rounded_mouse();
    DrawTextureV(tileset[curr_tile], pos, (Color){255, 255, 255, 100});
}

#define TILE_PAIR                                                                   \
    CLAY({.layout =                                                                 \
              {                                                                     \
                  .sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0)},              \
                  .layoutDirection = CLAY_LEFT_TO_RIGHT,                            \
                  .childGap = 32,                                                   \
              },                                                                    \
          .backgroundColor = GRUV_RED})

void render_tile_pairs(void) {
    for (usize i = 0; i < tileset_count - 1; i += 2) {
        TILE_PAIR {
            tileElement(i);
            tileElement(i + 1);
        }
    }

    if (tileset_count % 2 != 0) {
        TILE_PAIR { tileElement(tileset_count - 1); }
    }
}

void drag_window(void) {
    if (IsMouseButtonDown(MOUSE_MIDDLE_BUTTON)) {
        v2 v = GetMouseDelta();
        f32 s = get_window_scale();
        state.camera.offset.x += v.x / s;
        state.camera.offset.y += v.y / s;
    }
}

void render_ui(void) {
    Clay_SetLayoutDimensions(
        (Clay_Dimensions){state.screenWidth, state.screenHeight});
    Clay_SetPointerState((Clay_Vector2){state.mouse->x, state.mouse->y},
                         IsMouseButtonPressed(0));
    Clay_UpdateScrollContainers(
        true, (Clay_Vector2){GetMouseWheelMoveV().x, GetMouseWheelMoveV().y},
        GetFrameTime());
    Clay_BeginLayout();

    CLAY({.id = CLAY_ID("OuterContainer"),
          .layout = {.sizing = {CLAY_SIZING_PERCENT(0.1), CLAY_SIZING_GROW(0)},
                     .childGap = 2,
                     .layoutDirection = CLAY_LEFT_TO_RIGHT | CLAY_TOP_TO_BOTTOM},
          .backgroundColor = GRUV_DARK1}) {
        render_tile_pairs();
    }

    Clay_RenderCommandArray cmds = Clay_EndLayout();
    Clay_Raylib_Render(cmds, &state.font);
}

void add_tile(usize tile_idx) {
    if (state.mouse->x <= state.screenWidth * 0.1 || !IsMouseButtonDown(0)) {
        return;
    }

    const v2 pos = get_rounded_mouse();

    for (usize i = 0; i < tMap.count; i++) {
        v2 v = tMap.positions[i];
        if (v.x == pos.x && v.y == pos.y) {
            return;
        }
    }

    if (tMap.count >= tMap.capacity) {
        tMap.capacity *= 2;
        tMap.positions =
            realloc(tMap.positions, sizeof tMap.positions[0] * tMap.capacity);
        tMap.textures =
            realloc(tMap.textures, sizeof tMap.textures[0] * tMap.capacity);
        tMap.temp_ref =
            realloc(tMap.temp_ref, sizeof tMap.temp_ref[0] * tMap.capacity);
    }

    tMap.positions[tMap.count] = pos;
    tMap.textures[tMap.count] = tileset_strings[tile_idx];
    tMap.temp_ref[tMap.count] = tileset[tile_idx];
    tMap.count++;
    printf("%lu\n", tMap.count);
}

void render_placed_tiles(void) {
    for (usize i = 0; i < tMap.count; i++) {
        DrawTextureV(tMap.temp_ref[i], tMap.positions[i], WHITE);
    }
}

char** load_tiles(usize* out_count) {
    printf("==== v Tiles Found v ====\n");

    usize count;
    char** out = run_command("fd . assets/tiles", &count);

    for (usize i = 0; i < count; i++) {
        printf("%s\n", out[i]);
    }

    printf("==== ^ Tiles Found ^ ====\n");
    *out_count = count;
    return out;
}

void render(ecs_iter_t* _) {
    (void)_;
    render_ghost();
    render_placed_tiles();
}

void zoom(void) {
    f32 wheel = GetMouseWheelMove();
    if (wheel == 0) {
        return;
    }

    const v2 m = *state.mouse;
    const f32 old = state.camera.zoom;
    const f32 new = old + wheel * GetFrameTime() * 2.5;

    state.camera.offset.x = m.x - (m.x - state.camera.offset.x) * (new / old);
    state.camera.offset.y = m.y - (m.y - state.camera.offset.y) * (new / old);
    state.camera.zoom = new;
}

int main(void) {
    init_engine("Engine Template");
    clay_init();
    tMap = create_map();

    char** tiles_str = load_tiles(&tileset_count);

    for (usize i = 0; i < tileset_count; i++) {
        tileset[i] = LoadTexture(tiles_str[i]);
        tileset_strings[i] = tiles_str[i];
    }
    free(tiles_str);

    ECS_SYSTEM(state.world, render, OnCamera);
    Light lights[2] = {{5.0f, {-1.0f, 2.0f}, {1.0f, 1.0f, 1.0f}},
                       {0.2f, {0.180f, 0.320f}, {0.2f, 0.4f, 1.0f}}};

    Shader shader = LoadShader(NULL, "shader.glsl.frag");
    for (int i = 0; i < 2; i++) {
        char strLoc[32];
        char posLoc[32];
        char colorLoc[32];

        snprintf(strLoc, sizeof(strLoc), "lights[%d].str", i);
        snprintf(posLoc, sizeof(posLoc), "lights[%d].pos", i);
        snprintf(colorLoc, sizeof(colorLoc), "lights[%d].color", i);

        int strShaderLoc = GetShaderLocation(shader, strLoc);
        int posShaderLoc = GetShaderLocation(shader, posLoc);
        int colorShaderLoc = GetShaderLocation(shader, colorLoc);

        SetShaderValue(shader, strShaderLoc, &lights[i].strength,
                       SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader, posShaderLoc, &lights[i].pos, SHADER_UNIFORM_VEC2);
        SetShaderValue(shader, colorShaderLoc, &lights[i].color,
                       SHADER_UNIFORM_VEC3);
    }

    while (!WindowShouldClose()) {
        update_mouse();
        zoom();
        drag_window();

        BeginTextureMode(*state.screen);
        ClearBackground((Color)GRUV_DARK0);

        ecs_progress(state.world, GetFrameTime());
        add_tile(curr_tile);
        render_ui();
        EndTextureMode();
        BeginShaderMode(shader);
        draw_window();
        EndShaderMode();
    }

    CloseWindow();
    return 0;
}
