#include "renderer.hpp"
#include "audio.hpp"
#include "../tests/pilot.hpp"
#include "../tests/display_check.hpp"
#include "../tests/motion_preview.hpp"
#include "../tests/fx_preview.hpp"
#include <xinput.h>
#include <shlobj.h>
#include <chrono>
#include <fstream>
#include <sstream>
namespace fs = std::filesystem;
namespace dc {
static fs::path home, rootDir;
static std::ofstream journal;
void log(const std::string &text) {
    journal << text << std::endl;
    OutputDebugStringA((text + "\n").c_str());
}
static void save(const Settings &s, const fs::path &file = home / "settings.cfg") {
    std::ofstream f(file);
    for (int j = 0; j < OptCount; j++)
        f << j << " " << s.v[j] << "\n";
}
static void load(Settings &s, const fs::path &file = home / "settings.cfg") {
    std::ifstream f(file);
    int n;
    float v;
    while (f >> n >> v)
        if (n >= 0 && n < OptCount && std::isfinite(v)) {
            if (option(n).step == 1)
                v = std::round(v);
            s.v[n] = clamp(v, option(n).lo, option(n).hi);
        }
}
static constexpr int widths[] = {960, 1280, 1920, 2560}, heights[] = {540, 720, 1080, 1440};
struct IO {
    HWND hwnd{};
    bool key[256]{}, pressed[256]{}, focused = true, grab = false, minimized = false, close = false;
    int dx = 0, dy = 0, wheel = 0, w = 1280, h = 720;
    bool left = false, right = false, click = false, dbl = false;
    ULONGLONG tapped[256]{};
    XINPUT_GAMEPAD pad{};
    WORD buttons = 0, edges = 0;
    bool trigger = false, trigEdge = false, connected = false;
    void capture(bool on) {
        if (on == grab)
            return;
        grab = on;
        if (on) {
            RECT r;
            GetClientRect(hwnd, &r);
            MapWindowPoints(hwnd, nullptr, (POINT *)&r, 2);
            ClipCursor(&r);
            while (ShowCursor(FALSE) >= 0) {
            }
        } else {
            ClipCursor(nullptr);
            while (ShowCursor(TRUE) < 0) {
            }
        }
        dx = dy = 0;
    }
    void reset() {
        std::fill(std::begin(key), std::end(key), false);
        clear();
        left = right = false;
        buttons = edges = 0;
        trigger = false;
    }
    void clear() {
        memset(pressed, 0, sizeof(pressed));
        click = dbl = false;
        dx = dy = wheel = 0;
        edges = 0;
        trigEdge = false;
    }
    void padSample(XINPUT_GAMEPAD sample) {
        pad = sample;
        edges |= pad.wButtons & ~buttons;
        buttons = pad.wButtons;
        bool t = pad.bRightTrigger > 40;
        trigEdge |= t && !trigger;
        trigger = t;
    }
    void poll() {
        XINPUT_STATE s{};
        connected = XInputGetState(0, &s) == ERROR_SUCCESS;
        if (!focused || !connected)
            s = {};
        padSample(s.Gamepad);
    }
    V stick(SHORT x, SHORT y, float dz) {
        V a{x / 32768.f, 0, y / 32768.f};
        float l = len(a);
        return l <= dz ? V{} : unit(a) * sat((l - dz) / (1 - dz));
    }
    Input input(const Settings &cfg, float dt, bool edge) {
        Input in;
        V l = stick(pad.sThumbLX, pad.sThumbLY, cfg[Deadzone]),
          r = stick(pad.sThumbRX, pad.sThumbRY, cfg[Deadzone]);
        in.side = clamp(key['D'] - key['A'] + l.x, -1.f, 1.f);
        in.walk = clamp(key['W'] - key['S'] + l.z, -1.f, 1.f);
        in.turn = (edge ? dx * .0018f * cfg[Mouse] : 0) + r.x * cfg[Pad] * dt;
        in.tilt = (edge ? -dy * .0018f * cfg[Mouse] : 0) + r.z * cfg[Pad] * dt;
        in.sprint = key[VK_SHIFT] || (buttons & XINPUT_GAMEPAD_LEFT_THUMB);
        in.ads = right || pad.bLeftTrigger > 40;
        in.fire = left || trigger;
        if (edge) {
            in.jump = pressed[VK_SPACE] || (edges & XINPUT_GAMEPAD_A);
            in.reload = pressed['R'] || (edges & XINPUT_GAMEPAD_X);
            in.dodge = dbl || pressed[VK_CONTROL] || (edges & XINPUT_GAMEPAD_B);
            in.press = click || trigEdge;
            in.fire |= in.press;
            for (int k = 0; k < 3; k++)
                if (pressed['1' + k])
                    in.weapon = k;
            in.cycle = wheel                                     ? wheel > 0 ? -1 : 1
                       : (edges & XINPUT_GAMEPAD_RIGHT_SHOULDER) ? 1
                       : (edges & XINPUT_GAMEPAD_LEFT_SHOULDER)  ? -1
                                                                 : 0;
        }
        return in;
    }
};
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    IO *i = (IO *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_NCCREATE) {
        i = (IO *)((CREATESTRUCTW *)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)i);
        i->hwnd = h;
    }
    if (!i)
        return DefWindowProcW(h, m, w, l);
    switch (m) {
    case WM_CLOSE:
        i->close = true;
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_ACTIVATEAPP:
        i->focused = w != 0;
        if (!w) {
            i->capture(false);
            i->reset();
        }
        return 0;
    case WM_SIZE:
        i->w = LOWORD(l);
        i->h = HIWORD(l);
        i->minimized = w == SIZE_MINIMIZED || !i->w || !i->h;
        return 0;
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize = {720, 450};
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (w < 256 && !(l & (1ll << 30))) {
            i->pressed[w] = true;
            i->key[w] = true;
            if (w == 'W' || w == 'A' || w == 'S' || w == 'D') {
                ULONGLONG t = GetTickCount64();
                if (t - i->tapped[w] < 235)
                    i->dbl = true;
                i->tapped[w] = t;
            }
        }
        if (m == WM_SYSKEYDOWN)
            return DefWindowProcW(h, m, w, l);
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (w < 256)
            i->key[w] = false;
        return 0;
    case WM_LBUTTONDOWN:
        i->click = i->left = true;
        return 0;
    case WM_LBUTTONUP:
        i->left = false;
        return 0;
    case WM_RBUTTONDOWN:
        i->right = true;
        return 0;
    case WM_RBUTTONUP:
        i->right = false;
        return 0;
    case WM_MOUSEWHEEL:
        i->wheel += GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA;
        return 0;
    case WM_INPUT: {
        RAWINPUT r{};
        UINT n = sizeof(r);
        if (i->grab && GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) == sizeof(r) &&
            r.header.dwType == RIM_TYPEMOUSE) {
            i->dx += r.data.mouse.lLastX;
            i->dy += r.data.mouse.lLastY;
        }
        break;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
static void display(IO &io, const Settings &cfg) {
    // Presets specify a normal client size; discard a previous maximize state
    // before measuring decorations. Never replace visibility or other live HWND bits.
    if (IsZoomed(io.hwnd))
        ShowWindow(io.hwnd, SW_RESTORE);
    const DWORD current = static_cast<DWORD>(GetWindowLongPtrW(io.hwnd, GWL_STYLE));
    const DWORD style = (current & ~(WS_POPUP | WS_OVERLAPPEDWINDOW)) |
                        (cfg[Fullscreen] ? WS_POPUP : WS_OVERLAPPEDWINDOW);
    if (style != current) {
        SetLastError(ERROR_SUCCESS);
        if (!SetWindowLongPtrW(io.hwnd, GWL_STYLE, style) && GetLastError() != ERROR_SUCCESS)
            throw std::runtime_error("Cannot change window decorations");
    }
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(MonitorFromWindow(io.hwnd, MONITOR_DEFAULTTONEAREST), &mi))
        throw std::runtime_error("Cannot determine display bounds");
    RECT r = mi.rcMonitor;
    if (!cfg[Fullscreen]) {
        int n = (int)cfg[Res];
        RECT win{0, 0, widths[n], heights[n]};
        if (!AdjustWindowRectEx(&win, style, FALSE, static_cast<DWORD>(GetWindowLongPtrW(io.hwnd,GWL_EXSTYLE))))
            throw std::runtime_error("Cannot calculate window client area");
        int w = win.right - win.left, h = win.bottom - win.top;
        r.left = (mi.rcWork.left + mi.rcWork.right - w) / 2;
        r.top = std::max(mi.rcWork.top, (mi.rcWork.top + mi.rcWork.bottom - h) / 2);
        r.right = r.left + w;
        r.bottom = r.top + h;
    }
    if (!SetWindowPos(io.hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                      SWP_NOZORDER | SWP_NOACTIVATE | (current != style ? SWP_FRAMECHANGED : 0)))
        throw std::runtime_error("Cannot apply window size");
    RECT client{};
    if (!GetClientRect(io.hwnd,&client))throw std::runtime_error("Cannot measure resized window");
    io.w=client.right;io.h=client.bottom;
}
using Clock = std::chrono::steady_clock;
// Compare the HUD against DXGI's independent submission counter, using the real
// settings control and a stationary scene so the load is the same for all three runs.
static void checkPresentModes(Renderer &renderer, const IO &io) {
    Game probe;
    UI ui;
    Visuals visual;
    ui.control(probe, 1, 0, true, false); // Title -> Calibration
    ui.control(probe, 3, 0, false, false); // VSYNC
    visual.update(probe);
    for (int pass = 0; pass < 3; ++pass) {
        if (pass)
            ui.control(probe, 0, 0, true, false);
        if (probe.cfg[Vsync] != (pass != 1))
            throw std::runtime_error("VSYNC menu did not toggle");
        ui.build(probe, io.w, io.h);
        for (int i = 0; i < 12; ++i)
            renderer.render(probe, visual, ui, 1.f / 60);
        renderer.resetFrameRate();
        const UINT startCount = renderer.presentCount();
        const auto start = Clock::now();
        unsigned frames = 0;
        do {
            ui.build(probe, io.w, io.h);
            ui.drawFrameRate(renderer.frameRate());
            renderer.render(probe, visual, ui, 1.f / 60);
            ++frames;
        } while (renderer.frameRate() == 0 && Clock::now() - start < std::chrono::seconds(5));
        const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
        const UINT count = renderer.presentCount() - startCount;
        const double dxgiFps = count / seconds;
        log("VSYNC check " + std::string(pass == 1 ? "OFF" : "ON") + ": HUD " +
            std::to_string(renderer.frameRate()) + " FPS; DXGI " + std::to_string(count) +
            " presents / " + std::to_string(seconds) + " s = " + std::to_string(dxgiFps) + " FPS");
        if (count != frames || !renderer.frameRate() ||
            std::abs(renderer.frameRate() - dxgiFps) > std::max(3., dxgiFps * .08))
            throw std::runtime_error("FPS counter disagrees with DXGI presents");
    }
}
static void checkEndScreens(Game &game, Renderer &renderer, Visuals &visual, UI &ui, Audio &audio, const IO &io,
                            const fs::path &shots) {
    auto picture = [&](const wchar_t *name) {
        visual.update(game);
        ui.build(game, io.w, io.h);
        renderer.render(game, visual, ui, 1.f / 60, shots / name);
    };
    // Use the normal pause -> title -> deploy path, then allow the AI to win.
    ui.control(game, 0, 0, false, true);
    ui.control(game, 2, 0, true, false);
    ui.control(game, 0, 0, true, false);
    bool shotSpectator=false;
    for (int t = 0; t < 21600 && game.mode == Mode::Playing; t++) {
        game.tick(1.f / 120, {});
        if(game.observing()&&!shotSpectator&&game.mode==Mode::Playing){picture(L"spectator.bmp");shotSpectator=true;}
        game.sounds.clear();
    }
    if (game.mode != Mode::Lost||!shotSpectator)
        throw std::runtime_error("Acceptance: no loss screen");
    picture(L"loss.bmp");
    ui.control(game, 0, 0, true, false);
    bool combat = false;
    // Alternate inspection cameras use the live game scene, without HUD or viewmodel.
    auto inspect=[&](Camera c,const wchar_t* file){visual.update(game);visual.camera=c;UI clean;
        for(size_t k=visual.dynamic.size();k-->0;)if(visual.dynamic[k].i.params.z>0){
            visual.dynamic.erase(visual.dynamic.begin()+k);visual.keys.erase(visual.keys.begin()+k);}
        for(int k=0;k<12;k++)renderer.render(game,visual,clean,1.f/60,k==11?shots/file:fs::path{});};
    inspect({{-15.3f,8.9f,-19.6f},rotation(.45f,-.12f),.61f},L"overview.bmp");
    V trolley{5,.81f,-16};V trolleyCamera=trolley+V{-1.3f,.47f,-2.35f};
    inspect({trolleyCamera,axes(trolley-trolleyCamera),.47f},L"service-skid.bmp");
    // Wait for the unit to turn toward the arena instead of photographing its back at spawn.
    for(int k=0;k<70;k++){game.tick(1.f/120,{});game.sounds.clear();}
    const auto& subject=game.enemies.front();V look=subject.b.p+V{0,1.09f,0},cp=look+rotation(subject.yaw).apply({1.25f,.12f,3.35f});
    inspect({cp,axes(look-cp),.41f},L"sentinel.bmp");
    // Inspect each actual viewmodel at the same player pose and light. The live
    // acceptance run retains its inventory, RNG and AI state.
    for(int slot=0;slot<3;slot++){Game pose=game;pose.switchGun(slot);for(int k=0;k<48;k++)pose.tick(1.f/120,{});
        visual.update(pose);ui.build(pose,io.w,io.h);const wchar_t* name=slot==0?L"arc.bmp":slot==1?L"mk41.bmp":L"breach.bmp";
        for(int k=0;k<10;k++)renderer.render(pose,visual,ui,1.f/60,k==9?shots/name:fs::path{});}
    bool seenModel[3]={true,false,false};
    for (int t = 0; t < 38400 && game.mode == Mode::Playing; t++) {
        game.tick(1.f / 120, test::pilot(game, t));
        if (t % 6 == 0) {
            for(const auto& e:game.enemies)if(!seenModel[e.type]&&e.cool<.54f){
                V target=e.b.p+V{0,e.b.height*.54f,0};V dir=rotation(e.yaw).apply(unit(V{.64f,.11f,1}));
                float range=e.b.height*1.86f;if(game.world.ray(target,dir,range)<range-.06f)continue;
                inspect({target+dir*range,axes(-dir),.40f},e.type==1?L"heron.bmp":L"caisson.bmp");seenModel[e.type]=true;}
            visual.update(game);
            ui.build(game, io.w, io.h);
            bool shot = !combat && game.hit > 0 && game.flash > 0;
            renderer.render(game, visual, ui, .05f, shot ? shots / "combat.bmp" : fs::path{});
            combat |= shot;
            audio.play(game);
            game.sounds.clear();
        }
    }
    if (game.mode != Mode::Won || game.remaining!=1||game.winner!=0)
        throw std::runtime_error("Acceptance: royale round failed");
    picture(L"victory.bmp");
    log("End-to-end: elimination -> spectate -> retry -> last standing; player frags "+std::to_string(game.kills)+"; simulated seconds " +
        std::to_string(game.gameTime));
}
static void checkBindings(IO &io, const fs::path &dir) {
    Settings settings;
    settings.v[Fov] = 83;
    settings.v[TaaMix] = .73f;
    settings.v[NpcSkill]=2;
    save(settings, dir / "roundtrip.cfg");
    Settings loaded;
    load(loaded, dir / "roundtrip.cfg");
    for (int i = 0; i < OptCount; i++)
        if (std::abs(settings.v[i] - loaded.v[i]) > .0001f)
            throw std::runtime_error("Settings persistence test");
    Game menuGame;
    UI menu;
    menu.control(menuGame,1,0,true,false); // Title -> Calibration
    menu.control(menuGame,2,-1,false,false);
    if (menuGame.mode!=Mode::Settings || menuGame.cfg[NpcSkill]!=0)
        throw std::runtime_error("NPC skill menu test");
    menu.control(menuGame,0,0,true,false);
    if (menuGame.cfg[NpcSkill]!=1)
        throw std::runtime_error("NPC skill menu cycle test");
    SendMessage(io.hwnd, WM_KEYDOWN, 'D', 0);
    SendMessage(io.hwnd, WM_KEYDOWN, VK_SPACE, 0);
    SendMessage(io.hwnd, WM_LBUTTONDOWN, 0, 0);
    SendMessage(io.hwnd, WM_RBUTTONDOWN, 0, 0);
    SendMessage(io.hwnd, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    Input in = io.input(settings, 1.f / 120, true);
    if (!in.jump || !in.fire || !in.ads || !in.press || in.side != 1 || in.cycle != -1)
        throw std::runtime_error("Win32 binding test");
    io.reset();
    io.padSample({});
    XINPUT_GAMEPAD sample{};
    sample.sThumbLX = 600;
    sample.sThumbRY = 28000;
    sample.wButtons =
        XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_SHOULDER;
    sample.bRightTrigger = sample.bLeftTrigger = 255;
    io.padSample(sample);
    in = io.input(settings, 1.f / 120, true);
    if (in.side != 0 || in.tilt <= 0 || !in.jump || !in.sprint || !in.reload || !in.fire || !in.ads ||
        !in.press || in.cycle != 1)
        throw std::runtime_error("Synthetic pad binding test");
    io.padSample({});
    io.reset();
    log("Verified Win32 window messages, synthetic XInput mapping/deadzone and all saved settings");
}
static int run(HINSTANCE app, bool smoke, bool debug,bool displayCheck) {
    Game game;
    // Normal launches get a fresh draw; verification retains a repeatable opener.
    if(!smoke&&!displayCheck){
        LARGE_INTEGER now{};QueryPerformanceCounter(&now);
        game.rng.state=static_cast<uint32_t>(now.QuadPart)^GetCurrentProcessId();
        if(!game.rng.state)game.rng.state=1;
    }
    if (!smoke && !displayCheck)
        load(game.cfg);
    else if(smoke)
        game.cfg.v[Vsync] = 0;
    IO io;
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = app;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"DeadCurrentArena";
    if (!RegisterClassExW(&wc))
        throw std::runtime_error("Window class registration failed");
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"DEAD CURRENT  //  Relay 09", WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720, nullptr, nullptr, app, &io);
    if (!hwnd)
        throw std::runtime_error("Window creation failed");
    display(io, game.cfg);
    ShowWindow(hwnd, SW_SHOW);
    RAWINPUTDEVICE raw{1, 2, 0, hwnd};
    if (!RegisterRawInputDevices(&raw, 1, sizeof(raw)))
        throw std::runtime_error("Raw mouse registration failed");
    Renderer renderer(hwnd, io.w, io.h, rootDir / "data", debug);
    Audio audio;
    log(audio.active() ? "XAudio2 mastering voice ready" : "No playback endpoint; audio disabled");
    Visuals visual;
    UI ui;
    auto last = Clock::now(), benchStart = last;
    double acc = 0;
    int frame = 0;
    bool everPad = false;
    float rumble = 0;
    constexpr double tick = 1. / 120;
    fs::path shots = rootDir / "captures";
    if (smoke) {
        fs::create_directories(shots);
        checkBindings(io, shots);
    }
    std::vector<double> timings;
    double gpuSum = 0;
    while (!io.close && !ui.quit) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT)
                io.close = true;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (io.close)
            break;
        io.poll();
        everPad |= io.connected;
        auto now = Clock::now();
        double real = std::chrono::duration<double>(now - last).count();
        last = now;
        float dt = (float)clamp(real, 0., .08);
        if (io.minimized) {
            io.capture(false);
            WaitMessage();
            renderer.resetFrameRate();
            acc = 0;
            continue;
        }
        renderer.resize(io.w, io.h);
        if (!io.focused && game.mode == Mode::Playing && !smoke) {
            ui.control(game, 0, 0, false, true);
            acc = 0;
        }
        Mode before = game.mode;
        bool cancel = io.pressed[VK_ESCAPE] || (io.edges & XINPUT_GAMEPAD_START) ||
                      (game.mode != Mode::Playing && (io.edges & XINPUT_GAMEPAD_B));
        if (game.mode != Mode::Playing || cancel) {
            int nav = (io.pressed[VK_DOWN] || (io.edges & XINPUT_GAMEPAD_DPAD_DOWN)) -
                      (io.pressed[VK_UP] || (io.edges & XINPUT_GAMEPAD_DPAD_UP)),
                adj = (io.pressed[VK_RIGHT] || (io.edges & XINPUT_GAMEPAD_DPAD_RIGHT)) -
                      (io.pressed[VK_LEFT] || (io.edges & XINPUT_GAMEPAD_DPAD_LEFT));
            bool ok = io.pressed[VK_RETURN] || (io.edges & XINPUT_GAMEPAD_A);
            if (io.click && game.mode != Mode::Playing) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                int row = ui.menuRow(game, pt.x, pt.y);
                if (row >= 0) {
                    ui.selected = row;
                    ok = true;
                }
            }
            nav += io.wheel > 0 ? -1 : io.wheel < 0 ? 1 : 0;
            ui.control(game, nav, adj, ok, cancel);
            io.clear();
            if (before == Mode::Settings && !smoke && !ui.displayChanged && (adj || ok || before != game.mode))
                save(game.cfg);
        }
        if (ui.displayChanged) {
            display(io, game.cfg);
            ui.displayChanged = false;
            renderer.resize(io.w, io.h);
            if(!smoke)save(game.cfg);
        }
        if (smoke) {
            if (frame == 4)
                ui.control(game, 0, 0, true, false);
            if (frame == 170)
                ui.control(game, 0, 0, false, true);
            if (frame == 171)
                ui.control(game, 1, 0, true, false);
            if (frame == 172)
                ui.control(game, 0, -1, false, false);
            if (frame == 173) {
                display(io, game.cfg);
                renderer.resize(io.w, io.h);
            }
            if (frame == 176) {
                ui.control(game, 0, 1, false, false);
                display(io, game.cfg);
                renderer.resize(io.w, io.h);
            }
            if (frame == 182) {
                game.cfg.v[Fullscreen] = 1;
                display(io, game.cfg);
                renderer.resize(io.w, io.h);
                game.cfg.v[Blur] = 1;
                game.cfg.v[Dof] = 1;
            }
            if (frame == 192) {
                game.cfg.v[Fullscreen] = 0;
                display(io, game.cfg);
                renderer.resize(io.w, io.h);
                game.cfg.v[Blur] = 0;
                game.cfg.v[Dof] = 0;
            }
            if (frame == 178 || frame == 179)
                ui.control(game, 0, 0, false, true);
        }
        game.viewAspect=float(io.w)/io.h;
        io.capture(io.focused && game.mode == Mode::Playing && !smoke);
        if (game.mode == Mode::Playing) {
            acc += smoke && frame <= 205 ? 1. / 60 : dt;
            bool first = true;
            while (acc + 1e-10 >= tick) {
                Input in = io.input(game.cfg, (float)tick, first);
                if (smoke) {
                    in = {};
                    in.walk = frame < 76 ? .75f : 0;
                    in.side = frame > 80 && frame < 116 ? .7f : 0;
                    in.fire = frame > 65 && frame < 125;
                    in.jump = frame == 48 && first;
                    in.ads = frame > 125 && frame < 145;
                    in.reload = frame == 147;
                    in.weapon = frame == 190 ? 2 : -1;
                }
                game.tick((float)tick, in);
                if (first)
                    io.clear();
                first = false;
                acc -= tick;
            }
        } else if (game.mode==Mode::Won || game.mode==Mode::Lost) {
            acc+=dt;
            while(acc>=tick){game.tickEffects((float)tick);acc-=tick;}
        } else
            acc = 0;
        if (game.mode != before && game.mode != Mode::Settings && game.mode != Mode::Paused)
            ui.selected = 0;
        audio.play(game);
        for (auto &e : game.sounds)
            if (e.local && (int)e.sound < 3)
                rumble = .10f;
            else if (e.sound == Sound::Hurt)
                rumble = .22f;
        game.sounds.clear();
        if (io.connected) {
            rumble = std::max(0.f, rumble - dt);
            XINPUT_VIBRATION vib{};
            if (game.mode == Mode::Playing) {
                vib.wLeftMotorSpeed = (WORD)(sat(rumble * 3) * 45000);
                vib.wRightMotorSpeed = (WORD)(sat(rumble * 6) * 50000);
            }
            XInputSetState(0, &vib);
        }
        if(game.mode==Mode::Title)game.time+=dt;
        visual.update(game, game.mode == Mode::Playing ? sat((float)(acc / tick)) : 1.f);
        ui.build(game, io.w, io.h);
        ui.drawFrameRate(renderer.frameRate());
        fs::path capture;
        if(displayCheck&&(frame==4||frame==11))capture=home/(frame==4?"calibration-1440p.bmp":"after-deploy.bmp");
        if (smoke && (frame == 2 || frame == 88 || frame == 174))
            capture = shots / (frame == 2 ? "title.bmp" : frame == 88 ? "arena.bmp" : "settings.bmp");
        if(smoke&&frame==144)capture=shots/"mk41-ads.bmp";
        if(smoke&&frame==165)capture=shots/"mk41-reload.bmp";
        renderer.render(game, visual, ui, dt, capture);
        if(displayCheck&&test::DisplayCheck::afterPresent(hwnd,game,frame)){
            log("Display check passed: visible Calibration at all four presets, borderless round trip, deploy and pause.");break;}
        if (smoke) {
            if (frame == 205)
                benchStart = Clock::now();
            else if (frame > 205) {
                timings.push_back(real * 1000);
                gpuSum += renderer.lastGpuMs();
            }
            if (frame > 205 && std::chrono::duration<double>(Clock::now() - benchStart).count() >= 5) {
                double sec = std::chrono::duration<double>(Clock::now() - benchStart).count();
                std::sort(timings.begin(), timings.end());
                std::ostringstream msg;
                msg << "Benchmark | " << renderer.adapter << " | " << io.w << "x" << io.h << " | vsync off | "
                    << timings.size() / sec << " fps | mean " << 1000 * sec / timings.size() << " ms | p95 "
                    << timings[(size_t)(timings.size() * .95)] << " ms | GPU mean " << gpuSum / timings.size()
                    << " ms | frames " << timings.size() << " | elapsed " << sec << " s"
                    << " | debug " << renderer.debugActive() << " | XInput connected " << everPad;
                log(msg.str());
                checkPresentModes(renderer, io);
                checkEndScreens(game, renderer, visual, ui, audio, io, shots);
                if (wcsstr(GetCommandLineW(), L"--fx-preview"))
                    test::fxPreview(renderer, shots / "combat-fx");
                if (wcsstr(GetCommandLineW(), L"--motion-preview"))
                    test::motionPreview(renderer, shots / "motion");
                break;
            }
        }
        ++frame;
    }
    io.capture(false);
    if (!smoke)
        save(game.cfg);
    XINPUT_VIBRATION stop{};
    XInputSetState(0, &stop);
    renderer.validate();
    DestroyWindow(hwnd);
    log("Normal shutdown");
    return 0;
}
} // namespace dc
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR args, int) {
    using namespace dc;
    bool smoke = wcsstr(args, L"--smoke") != nullptr;
    bool displayCheck=wcsstr(args,L"--display-check")!=nullptr;
    bool debug = smoke || displayCheck || wcsstr(args, L"--debug") != nullptr;
#ifdef _DEBUG
    debug = true;
#endif
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        wchar_t exe[32768];
        GetModuleFileNameW(nullptr, exe, 32768);
        rootDir = fs::path(exe).parent_path();
        PWSTR path = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) {
            home = fs::path(path) / "DeadCurrent";
            CoTaskMemFree(path);
        } else
            home = rootDir;
        if(displayCheck)home=rootDir/"display-check";
        fs::create_directories(home);
        journal.open(smoke ? rootDir / "smoke.log" : home / "game.log", std::ios::trunc);
        int result = run(inst, smoke, debug,displayCheck);
        CoUninitialize();
        return result;
    } catch (const std::exception &e) {
        log(std::string("FATAL: ") + e.what());
        if (!smoke&&!displayCheck)
            MessageBoxA(nullptr, e.what(), "Dead Current", MB_ICONERROR);
        CoUninitialize();
        return 1;
    }
}
