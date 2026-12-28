#include "player.h"

#include <SDL.h>
#include <stdio.h>
#include <string.h>

/* The interactive host presents the 320 by 240 RGB565 scene frame through a
 * streaming texture. The destination rectangle is integer-scaled and centred
 * by the shared viewport helper, so presentation does not depend on any
 * renderer logical-size behavior. Guest time comes from the shared 60 Hz
 * accumulator; the display refresh rate only decides how often a frame is
 * shown. Only the integer scale mode exists, so configurable scaling stays a
 * later concern and the command line already refuses every other mode. */

_Static_assert(DB_FRAME_STRIDE_BYTES == DB_FRAME_WIDTH * 2U, "RGB565 row pitch");

#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "the player presents little-endian RGB565 frames"
#endif

enum {
    DB_PLAYER_WINDOW_WIDTH = 960,
    DB_PLAYER_WINDOW_HEIGHT = 720,
    DB_PLAYER_STICK_DEADZONE = 8000,
    DB_PLAYER_STICK_CENTRE = 128
};

/* One preallocated buffer serves both the frame copy and the texture upload,
 * so the event loop never allocates. */
static uint8_t player_frame[DB_FRAME_BYTES];

static int report_refusal(enum db_player_refusal refusal) {
    (void)fprintf(stderr, "dreamblast-player: %s\n", db_player_refusal_token(refusal));
    (void)fprintf(stderr, "dreamblast-player: %s\n", db_player_refusal_message(refusal));
    if (refusal == DB_PLAYER_REFUSAL_VIDEO_UNAVAILABLE) return DB_PLAYER_EXIT_UNAVAILABLE;
    return DB_PLAYER_EXIT_INTERNAL;
}

/* Keyboard state is read by scancode each frame. Only scene button bits leave
 * this function; the host action sentinels are handled from key events. */
static uint16_t keyboard_buttons(const Uint8 *keys) {
    static const SDL_Scancode codes[] = {
        SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_SPACE, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_A,
        SDL_SCANCODE_S, SDL_SCANCODE_RETURN
    };
    uint16_t mask = 0U;
    for (size_t index = 0U; index < sizeof(codes) / sizeof(codes[0]); ++index) {
        if (keys[codes[index]] == 0U) continue;
        const uint16_t bit = db_player_key_bit((int)codes[index]);
        if ((bit & DB_SCENE_BUTTON_MASK) != 0U) mask |= bit;
    }
    return mask;
}

/* Controller buttons map by label, so a remapped pad keeps its logical face
 * buttons. Only scene button bits leave this function. */
static uint16_t controller_buttons(SDL_GameController *controller) {
    uint16_t mask = 0U;
    if (controller == NULL) return 0U;
    for (int button = 0; button < (int)SDL_CONTROLLER_BUTTON_MAX; ++button) {
        if (SDL_GameControllerGetButton(controller, (SDL_GameControllerButton)button) == 0) continue;
        const uint16_t bit = db_player_controller_bit(button);
        if ((bit & DB_SCENE_BUTTON_MASK) != 0U) mask |= bit;
    }
    return mask;
}

/* The left stick is reported as a signed 16-bit axis. Centre is 128 and the
 * full travel maps to 0 through 255; a small deadzone keeps a resting stick
 * centred. */
static uint8_t stick_value(Sint16 axis) {
    if (axis > -DB_PLAYER_STICK_DEADZONE && axis < DB_PLAYER_STICK_DEADZONE) {
        return (uint8_t)DB_PLAYER_STICK_CENTRE;
    }
    int scaled = (int)(axis / 256) + DB_PLAYER_STICK_CENTRE;
    if (scaled < 0) scaled = 0;
    if (scaled > 255) scaled = 255;
    return (uint8_t)scaled;
}

/* A trigger rests at zero and reaches full travel at the top of its range. */
static uint8_t trigger_value(Sint16 axis) {
    if (axis <= 0) return 0U;
    return (uint8_t)(((int)axis * 255) / 32767);
}

/* Reset is a host action: the loaded image is restored and a neutral input is
 * submitted so no button stays held across the reset. */
static int host_reset(db_machine *machine) {
    if (db_reset(machine) != DB_OK) return 0;
    const db_scene_input neutral = { 0U, 0U, 0U,
                                     (uint8_t)DB_PLAYER_STICK_CENTRE,
                                     (uint8_t)DB_PLAYER_STICK_CENTRE };
    return db_submit_input(machine, &neutral) == DB_OK;
}

static void destroy_presentation(SDL_Texture *texture, SDL_Renderer *renderer,
                                 SDL_Window *window) {
    if (texture != NULL) SDL_DestroyTexture(texture);
    if (renderer != NULL) SDL_DestroyRenderer(renderer);
    if (window != NULL) SDL_DestroyWindow(window);
    SDL_Quit();
}

int db_player_run_interactive(const db_player_options *options,
                              const db_player_image *image) {
    /* Video comes first: with no usable display or video runtime there is
     * nothing to present, and the refusal must happen before any window. */
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        return report_refusal(DB_PLAYER_REFUSAL_VIDEO_UNAVAILABLE);
    }
    /* Controller support is optional; a refusal here only means no pad. */
    (void)SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver == NULL || strcmp(driver, "dummy") == 0 || strcmp(driver, "offscreen") == 0) {
        SDL_Quit();
        return report_refusal(DB_PLAYER_REFUSAL_VIDEO_UNAVAILABLE);
    }

    (void)SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    SDL_Window *window = SDL_CreateWindow("dreamblast-player",
                                          SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          DB_PLAYER_WINDOW_WIDTH, DB_PLAYER_WINDOW_HEIGHT,
                                          SDL_WINDOW_SHOWN);
    if (window == NULL) {
        SDL_Quit();
        return report_refusal(DB_PLAYER_REFUSAL_INIT_FAILED);
    }
    int fullscreen = 0;
    if (options->fullscreen) {
        if (SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0) {
            destroy_presentation(NULL, NULL, window);
            return report_refusal(DB_PLAYER_REFUSAL_INIT_FAILED);
        }
        fullscreen = 1;
    }
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (renderer == NULL) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (renderer == NULL) {
        destroy_presentation(NULL, NULL, window);
        return report_refusal(DB_PLAYER_REFUSAL_INIT_FAILED);
    }
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565,
                                             SDL_TEXTUREACCESS_STREAMING,
                                             (int)DB_FRAME_WIDTH, (int)DB_FRAME_HEIGHT);
    if (texture == NULL) {
        destroy_presentation(NULL, renderer, window);
        return report_refusal(DB_PLAYER_REFUSAL_INIT_FAILED);
    }

    db_machine *machine = NULL;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) {
        destroy_presentation(texture, renderer, window);
        return report_refusal(DB_PLAYER_REFUSAL_INTERNAL);
    }
    if (db_load(machine, image->bytes, image->length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
        db_destroy(machine);
        destroy_presentation(texture, renderer, window);
        return report_refusal(DB_PLAYER_REFUSAL_INTERNAL);
    }
    const db_scene_input neutral = { 0U, 0U, 0U,
                                     (uint8_t)DB_PLAYER_STICK_CENTRE,
                                     (uint8_t)DB_PLAYER_STICK_CENTRE };
    if (db_submit_input(machine, &neutral) != DB_OK) {
        db_destroy(machine);
        destroy_presentation(texture, renderer, window);
        return report_refusal(DB_PLAYER_REFUSAL_INTERNAL);
    }

    if (!options->quiet) {
        (void)printf("dreamblast-player: presenting %ux%u, Esc quits, F11 toggles fullscreen\n",
                     (unsigned)DB_FRAME_WIDTH, (unsigned)DB_FRAME_HEIGHT);
    }

    db_player_cadence cadence;
    memset(&cadence, 0, sizeof(cadence));
    cadence.last_ns = SDL_GetTicks64() * UINT64_C(1000000);
    SDL_GameController *controller = NULL;
    int running = 1;
    enum db_player_refusal failure = DB_PLAYER_REFUSAL_NONE;

    while (running && failure == DB_PLAYER_REFUSAL_NONE) {
        SDL_Event event;
        while (SDL_PollEvent(&event) != 0) {
            switch (event.type) {
            case SDL_QUIT:
                running = 0;
                break;
            case SDL_KEYDOWN:
                /* Auto-repeat is ignored so a held key cannot reset the guest
                 * or toggle fullscreen repeatedly. */
                if (event.key.repeat != 0U) break;
                if (event.key.keysym.scancode == SDL_SCANCODE_ESCAPE) {
                    running = 0;
                } else if (event.key.keysym.scancode == SDL_SCANCODE_R) {
                    if (!host_reset(machine)) failure = DB_PLAYER_REFUSAL_INTERNAL;
                } else if (event.key.keysym.scancode == SDL_SCANCODE_F11 ||
                           (event.key.keysym.scancode == SDL_SCANCODE_RETURN &&
                            (event.key.keysym.mod & KMOD_ALT) != 0U)) {
                    const int next = fullscreen ? 0 : 1;
                    if (SDL_SetWindowFullscreen(
                            window, next ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) == 0) {
                        fullscreen = next;
                    }
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                /* The add event carries a device index; open only when no pad
                 * is already open, so a burst cannot leak handles. */
                if (controller == NULL) {
                    controller = SDL_GameControllerOpen(event.cdevice.which);
                }
                break;
            case SDL_CONTROLLERDEVICEREMOVED: {
                /* The remove event carries an instance ID, which is not the
                 * device index used to open the handle. */
                SDL_GameController *gone =
                    SDL_GameControllerFromInstanceID(event.cdevice.which);
                if (gone != NULL && gone == controller) {
                    SDL_GameControllerClose(controller);
                    controller = NULL;
                }
                break;
            }
            case SDL_CONTROLLERBUTTONDOWN:
                if (event.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) {
                    if (!host_reset(machine)) failure = DB_PLAYER_REFUSAL_INTERNAL;
                }
                break;
            case SDL_CONTROLLERDEVICEREMAPPED:
                /* Button state is polled every frame, so no cache is refreshed. */
                break;
            default:
                break;
            }
        }
        if (!running || failure != DB_PLAYER_REFUSAL_NONE) break;

        const Uint8 *keys = SDL_GetKeyboardState(NULL);
        db_scene_input input;
        input.pressed_buttons =
            (uint16_t)((keyboard_buttons(keys) | controller_buttons(controller)) &
                       DB_SCENE_BUTTON_MASK);
        input.stick_x = (uint8_t)DB_PLAYER_STICK_CENTRE;
        input.stick_y = (uint8_t)DB_PLAYER_STICK_CENTRE;
        input.left_trigger = 0U;
        input.right_trigger = 0U;
        if (controller != NULL) {
            input.stick_x = stick_value(
                SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX));
            input.stick_y = stick_value(
                SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY));
            input.left_trigger = trigger_value(
                SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT));
            input.right_trigger = trigger_value(
                SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
        }
        if (db_submit_input(machine, &input) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            break;
        }

        const uint64_t now_ns = SDL_GetTicks64() * UINT64_C(1000000);
        const unsigned slices = db_player_tick(machine, now_ns, &cadence);

        db_framebuffer_snapshot snapshot;
        memset(&snapshot, 0, sizeof(snapshot));
        const db_status status =
            db_copy_framebuffer(machine, player_frame, sizeof(player_frame), &snapshot);
        if (status == DB_OK) {
            if (snapshot.valid != 1U || snapshot.width != DB_FRAME_WIDTH ||
                snapshot.height != DB_FRAME_HEIGHT ||
                snapshot.stride_bytes != DB_FRAME_STRIDE_BYTES ||
                snapshot.format != DB_PIXEL_FORMAT_RGB565_LE ||
                snapshot.length_bytes != DB_FRAME_BYTES) {
                failure = DB_PLAYER_REFUSAL_INTERNAL;
                break;
            }
        } else if (status == DB_NO_OUTPUT) {
            /* The guest has not selected a frame tuple yet; present black. */
            memset(player_frame, 0, sizeof(player_frame));
        } else {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            break;
        }
        if (SDL_UpdateTexture(texture, NULL, player_frame,
                              (int)DB_FRAME_STRIDE_BYTES) != 0) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            break;
        }

        int out_w = 0;
        int out_h = 0;
        if (SDL_GetRendererOutputSize(renderer, &out_w, &out_h) != 0) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            break;
        }
        const db_player_rect rect = db_player_viewport(out_w, out_h);
        const SDL_Rect destination = { rect.x, rect.y, rect.width, rect.height };
        (void)SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        (void)SDL_RenderClear(renderer);
        (void)SDL_RenderCopy(renderer, texture, NULL, &destination);
        SDL_RenderPresent(renderer);

        /* The guest runs on the accumulator, so an idle turn can sleep briefly
         * instead of spinning while waiting for the next slice. */
        if (slices == 0U) SDL_Delay(1);
    }

    if (controller != NULL) SDL_GameControllerClose(controller);
    db_destroy(machine);
    destroy_presentation(texture, renderer, window);
    if (failure != DB_PLAYER_REFUSAL_NONE) return report_refusal(failure);
    return DB_PLAYER_EXIT_OK;
}
