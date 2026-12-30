#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <mutex>
#include <cstring>

#include "App.hpp"
#include "logging.hpp"

namespace pse {

struct App::Impl {
    SDL_Window* win{nullptr};
    SDL_Texture* vram_tex{nullptr};
    SDL_Renderer* renderer{nullptr};

    std::mutex vram_buf_mx{};
    std::unique_ptr<u16[]> vram_buf; // MUST LOCK
    bool vram_buf_updated{false};

    std::unique_ptr<u16[]> vram_local_buf;

    Controller* p1;
};

App::App(Controller* p1) : m_imp(std::make_unique<Impl>()) {
    m_imp->vram_buf = std::make_unique<u16[]>(VRAM_SIZE);
    m_imp->vram_local_buf = std::make_unique<u16[]>(VRAM_SIZE);
    m_imp->p1 = p1;
}

App::~App() = default;

bool App::init(){
    if (!SDL_Init(SDL_INIT_VIDEO)){
        LOG_DBG("SDL could not init video");
        return false;
    }

    if ((m_imp->win = SDL_CreateWindow(
                    "VRAM view", VRAM_WIDTH, VRAM_HEIGHT,
                    SDL_WINDOW_ALWAYS_ON_TOP | SDL_WINDOW_HIGH_PIXEL_DENSITY
                    )) == nullptr){
        LOG_DBG("SDL could not create window");
        return false;
    }

    m_imp->renderer = SDL_CreateRenderer(m_imp->win, nullptr);
    SDL_SetRenderVSync(m_imp->renderer, 1);

    m_imp->vram_tex = SDL_CreateTexture(
        m_imp->renderer,
        SDL_PIXELFORMAT_ABGR1555,
        SDL_TEXTUREACCESS_STREAMING,
        VRAM_WIDTH, VRAM_HEIGHT 
    );
    SDL_SetTextureScaleMode(m_imp->vram_tex, SDL_SCALEMODE_NEAREST);

    return true;
}

void App::run(){
    bool running = true;
    SDL_Event e;

    while (running) {
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) {
                running = false;
            }
        }

        // keyboard
        const bool* keys = SDL_GetKeyboardState(NULL);
        u16 switches = 0;

#define MAP_SWITCH(key, sw) \
        if (keys[SDL_SCANCODE_##key]) switches |= Controller::sw 

        MAP_SWITCH(H, START);
        MAP_SWITCH(G, SEL);
        MAP_SWITCH(I, TRI);
        MAP_SWITCH(J, SQR);
        MAP_SWITCH(L, CIR);
        MAP_SWITCH(K, X);
        MAP_SWITCH(E, UP);
        MAP_SWITCH(D, DOWN);
        MAP_SWITCH(F, RIGHT);
        MAP_SWITCH(S, LEFT);
        MAP_SWITCH(W, L1);
        MAP_SWITCH(O, R1);
        MAP_SWITCH(Q, L2);
        MAP_SWITCH(P, R2);

#undef MAP_SWITCH

        m_imp->p1->set_switches(switches);

        // rendering
        bool upd_tex_ready = false;
        {
            std::lock_guard lock1(m_imp->vram_buf_mx);
            if (m_imp->vram_buf_updated){
                m_imp->vram_buf_updated = false;
                std::memcpy(m_imp->vram_local_buf.get(),
                            m_imp->vram_buf.get(),
                            VRAM_SIZE * sizeof(u16));
                upd_tex_ready = true;
            }
        }

        if (upd_tex_ready){
            SDL_UpdateTexture(m_imp->vram_tex,
                              nullptr,
                              m_imp->vram_local_buf.get(),
                              VRAM_WIDTH * sizeof(u16));
        }
        SDL_SetRenderDrawColor(m_imp->renderer, 0, 0, 0, 255);
        SDL_RenderClear(m_imp->renderer);
        SDL_RenderTexture(m_imp->renderer, m_imp->vram_tex, NULL, NULL);
        SDL_RenderPresent(m_imp->renderer);
    }

    SDL_DestroyWindow(m_imp->win);
    SDL_Quit();
}

void App::vram_into_buf(const u16* p){
    std::lock_guard lock1(m_imp->vram_buf_mx);
    std::memcpy(m_imp->vram_buf.get(), p, VRAM_SIZE * sizeof(u16));
    for (usize i=0; i<VRAM_SIZE; i++){
        m_imp->vram_buf[i] |= 0x8000; // always show
    }
    m_imp->vram_buf_updated = true;
}


};
