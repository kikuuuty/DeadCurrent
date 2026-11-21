#include "presentation.hpp"
#include <cstdio>
namespace dc {
static constexpr int perPage = 7;
constexpr int pageCount=(NpcSkill+perPage-1)/perPage;
static int rows(int page){return page==0?perPage+1:perPage;}
// Keep serialized option IDs stable. Put NPC skill next to display options on page one.
static int settingAt(int page,int row){if(page)return page*perPage+row;return row==2?NpcSkill:row>2?row-1:row;}
static const F4 white{.94f, .93f, .87f, 1}, dim{.69f, .73f, .72f, 1}, lime{.99f, .64f, .27f, 1},
    panel{.026f, .044f, .052f, .75f}, orange{1, .36f, .14f, 1};
void UI::quad(float x, float y, float width, float height, float u, float v, float du, float dv, F4 c) {
    float l = 2 * x / w - 1, r = 2 * (x + width) / w - 1, t = 1 - 2 * y / h, b = 1 - 2 * (y + height) / h;
    UIVertex a{l, t, u, v, c}, bb{r, t, u + du, v, c}, cc{l, b, u, v + dv, c}, dd{r, b, u + du, v + dv, c};
    vertices.insert(vertices.end(), {a, bb, cc, cc, bb, dd});
}
void UI::rect(float x, float y, float width, float height, F4 c) {
    quad(x, y, width, height, .5f / 1024, .5f / 384, 0, 0, c);
}
void UI::text(float x, float y, float size, std::string_view s, F4 c) {
    for (unsigned char k : s) {
        if (k > 31 && k < 128) {
            int n = k - 32;
            quad(x, y, size * .90f, size, ((n % 16) * 64.f) / 1024, ((n / 16) * 64.f) / 384, 56.f / 1024,
                 64.f / 384, c);
        }
        x += size * (k>='a'&&k<='z'?.525f:.565f);
    }
}
void UI::drawFrameRate(int fps) {
    char label[24] = "-- FPS";
    if (fps > 0)
        sprintf_s(label, "%d FPS", fps);
    text(7 * scale, 5 * scale, 15 * scale, label, {0, 0, 0, .9f});
    text(6 * scale, 4 * scale, 15 * scale, label, {.58f, .96f, .39f, 1});
}
int UI::menuRow(const Game &g, int px, int py) const {
    if (g.mode == Mode::Playing || w < 2)
        return -1;
    bool settings = g.mode == Mode::Settings;
    if(g.mode==Mode::Title){float x=px/scale,y=py/scale-(h/scale*.43f+113.f);return x>=56&&x<=427&&y>=0&&y<4*43?int(y/43):-1;}
    float x = px / scale, y = py / scale - h / scale * .18f - (settings ? 152.f : 170.f);
    if (x < 52 || x > 610 || y < 0)
        return -1;
    int row = (int)(y / (settings ? 36.f : 51.f));
    int count = settings ? rows(page) + 2 : g.mode == Mode::Lost || g.mode == Mode::Won ? 2 : 3;
    return row < count ? row : -1;
}
void UI::control(Game &g, int nav, int adjust, bool ok, bool cancel) {
    if (g.mode == Mode::Playing) {
        if (cancel) {
            g.mode = Mode::Paused;
            selected = 0;
            g.sound(Sound::Click);
        }
        return;
    }
    if (nav || adjust || ok || cancel)
        g.sound(Sound::Click);
    if (g.mode == Mode::Settings) {
        if (cancel) {
            g.mode = g.back;
            selected = 0;
            return;
        }
        const int nrows=rows(page);
        selected = (selected + nav + nrows + 2) % (nrows + 2);
        if (selected == nrows) {
            if (ok || adjust) {
                page = (page + (adjust < 0 ? -1 : 1) + pageCount) % pageCount;
                selected = 0;
            }
            return;
        }
        if (selected == nrows + 1) {
            if (ok) {
                g.mode = g.back;
                selected = 0;
            }
            return;
        }
        int n = settingAt(page,selected);
        if (n < OptCount && (adjust || ok)) {
            auto o = option(n);
            float val = g.cfg.v[n] + (adjust ? adjust : 1) * o.step;
            if (ok && val > o.hi + .001f)
                val = o.lo;
            g.cfg.v[n] = clamp(val, o.lo, o.hi);
            if (n == Res || n == Fullscreen)
                displayChanged = true;
        }
        return;
    }
    bool end = g.mode == Mode::Lost || g.mode == Mode::Won;
    int count = end ? 2 : g.mode==Mode::Title?4:3;
    selected = (selected + nav + count) % count;
    if (cancel && g.mode == Mode::Paused) {
        g.mode = Mode::Playing;
        return;
    }
    if (!ok)
        return;
    if (selected == 0) {
        if (g.mode == Mode::Paused)
            g.mode = Mode::Playing;
        else
            g.start(g.mode==Mode::Title?Rules::Royale:g.rules);
    } else if (selected == 1 && !end) {
        g.back = g.mode;
        g.mode = Mode::Settings;
        page = selected = 0;
    } else if(g.mode==Mode::Title&&selected==2){g.start(Rules::Waves);selected=0;}
    else if (g.mode == Mode::Title)
        quit = true;
    else {
        g.mode = Mode::Title;
        selected = 0;
    }
}
void UI::build(const Game &g, int width, int height) {
    vertices.clear();
    w = width;
    h = height;
    scale = std::min(w / 1280.f, h / 720.f);
    float s = scale, W = w / s, H = h / s;
    auto box = [&](float x, float y, float dx, float dy, F4 c) { rect(x * s, y * s, dx * s, dy * s, c); };
    auto txt = [&](float x, float y, float sz, std::string_view str, F4 c) {
        text(x * s, y * s, sz * s, str, c);
    };
    char buf[128];
    if(g.mode==Mode::Title){
        // A continuous density ramp lets the machinery remain visible behind the title.
        size_t base=vertices.size();box(0,0,W*.72f,H,{.009f,.019f,.024f,.94f});
        for(int idx:{1,4,5})vertices[base+idx].color.w=0;
        box(0,0,W,35,{.014f,.021f,.023f,.78f});txt(90,9,16,"T I D E W O R K S     /     CIVIL DEFENCE NETWORK",dim);
        txt(W-265,9,16,"SECTOR 09    |    18:47",lime);
        float y=H*.43f;box(57,y-174,38,4,lime);txt(57,y-154,17,"FIELD RECORD   09 / A",lime);
        txt(51,y-126,108,"dead",white);txt(51,y-44,108,"current",white);
        txt(57,y+68,19,"SOLO  /  FIVE IN. ONE OUT.",dim);
        for(int j=0;j<4;j++){float yy=y+113+j*43.f;bool sel=j==selected;
          box(56,yy,363,37,sel?F4{.89f,.60f,.27f,.93f}:F4{.012f,.021f,.024f,.48f});
          txt(70,yy+6,21,j==0?"01   YARD ROYALE":j==1?"02   CALIBRATION":j==2?"03   CLASSIC WAVES":"04   DISCONNECT",sel?F4{.06f,.059f,.049f,1}:dim);}
        txt(57,H-42,16,"ARROWS / D-PAD     ENTER / A : SELECT",dim);
        txt(W-269,H-44,18,"PUMP HALL    //    03",white);return;
    }
    if (g.mode != Mode::Playing) {
        box(0, 0, W, H, {.012f, .024f, .032f, .34f});
        float x = 56, y = H * .18f;
        box(x - 22, y - 22, 606, g.mode == Mode::Settings ? 536.f : 384.f, panel);
        box(x - 22, y - 22, 606, 3, lime);
        txt(x, y, 18, "FIELD SYSTEMS    /    SECTOR 09", lime);
        const char *title = g.mode == Mode::Title    ? "DEAD CURRENT"
                            : g.mode == Mode::Paused ? "SUSPENDED"
                            : g.mode == Mode::Lost   ? (g.rules==Rules::Royale?"ELIMINATED":"SIGNAL LOST")
                            : g.mode == Mode::Won    ? (g.rules==Rules::Royale?"LAST STANDING":"RELAY SECURED")
                                                     : "CALIBRATION";
        txt(x, y + 32, 63, title, white);
        if (g.mode == Mode::Settings) {
            static const char *pages[] = {"01 / DISPLAY + INPUT + NPC", "02 / SOUND + RENDER", "03 / OPTICS + SPEED",
                                          "04 / MOVEMENT", "05 / LENS + HANDLING"};
            txt(x, y + 111, 19, pages[page], lime);
            const int nrows=rows(page);
            for (int j = 0; j < nrows + 2; j++) {
                int n = settingAt(page,j);
                float yy = y + 155 + j * 36.f;
                bool sel = j == selected;
                if (sel)
                    box(x - 4, yy - 3, 558, 34, {.22f, .29f, .16f, 1});
                std::string_view name = j == nrows       ? "NEXT GROUP  >>"
                                        : j == nrows + 1 ? "RETURN"
                                                           : option(n).name;
                txt(x + 8, yy, 22, name, sel ? white : dim);
                if (j < nrows) {
                    if (n == Res) {
                        static const char *rr[] = {"960 X 540", "1280 X 720", "1920 X 1080", "2560 X 1440"};
                        sprintf_s(buf, "%s", rr[(int)g.cfg.v[n]]);
                    } else if(n==NpcSkill){constexpr const char* levels[]={"ROOKIE","REGULAR","VETERAN"};sprintf_s(buf,"%s",levels[(int)g.cfg[NpcSkill]]);}
                    else if (option(n).hi == 1 && option(n).lo == 0 && option(n).step == 1)
                        sprintf_s(buf, "%s", g.cfg.v[n] ? "ON" : "OFF");
                    else
                        sprintf_s(buf, "%.2f", g.cfg.v[n]);
                    txt(x + 372, yy, 21, buf, lime);
                }
            }
        } else {
            const char *subtitle = g.mode == Mode::Title    ? "REACTOR YARD   //   WAVE SURVIVAL"
                                   : g.mode == Mode::Paused ? "LOCAL SIMULATION ON HOLD"
                                   : g.mode == Mode::Won    ? "ALL FOUR INCURSIONS CLEARED"
                                                            : "OPERATOR TELEMETRY OFFLINE";
            if(g.rules==Rules::Royale&&(g.mode==Mode::Lost||g.mode==Mode::Won)){
                sprintf_s(buf,"PLACE %d / 5    FRAGS %d    WINNER %s",g.table[0].place,g.kills,callsign(g.winner));txt(x,y+111,21,buf,dim);
                float rx=W-360;box(rx,y,320,244,panel);txt(rx+14,y+9,18,"FINAL STANDINGS  /  FRAGS",lime);
                for(int rank=1;rank<=entrants;rank++)for(int id=0;id<entrants;id++)if(g.table[id].place==rank){
                    sprintf_s(buf,"%02d   %-7s     %d",rank,callsign(id),g.table[id].frags);
                    txt(rx+15,y+13+rank*36.f,22,buf,id==0?lime:white);}
            }else txt(x, y + 111, 21, subtitle, dim);
            bool end = g.mode == Mode::Lost || g.mode == Mode::Won;
            const char *menu[] = {g.mode == Mode::Title ? "DEPLOY"
                                  : end                 ? "REDEPLOY"
                                                        : "RESUME",
                                  end ? "TITLE SCREEN" : "CALIBRATION",
                                  g.mode == Mode::Title ? "EXIT" : "TITLE SCREEN"};
            for (int j = 0; j < (end ? 2 : 3); j++) {
                float yy = y + 174 + j * 51.f;
                if (j == selected) {
                    box(x - 2, yy - 4, 546, 46, {.19f, .24f, .15f, 1});
                    box(x - 2, yy - 4, 4, 46, lime);
                }
                sprintf_s(buf, "0%d   %s", j + 1, menu[j]);
                txt(x + 15, yy, 30, buf, j == selected ? white : dim);
            }
        }
        txt(x, H - 50, 19, "ARROWS / D-PAD    ENTER / A : SELECT    ESC / B : BACK", white);
        return;
    }
    float cx = W / 2, cy = H / 2, gap = 5 + (g.gun == 2 ? 5.f : 1.f) * (1 - g.aim) + g.kick * 90;
    bool royale=g.rules==Rules::Royale;
    if(royale){
        if(!g.observing()){
            const Enemy* tagged=nullptr;float best=.994f;V eye=g.eye(),aim=g.camera().f;
            for(const auto& e:g.enemies){V p=e.b.p+V{0,e.b.height*.71f,0},d=p-eye;float score=dot(unit(d),aim);
                if(score>best&&g.world.sight(eye,p)){best=score;tagged=&e;}}
            if(tagged){box(cx-53,cy+38,106,23,panel);txt(cx-43,cy+41,16,callsign(tagged->id),lime);
                box(cx-53,cy+61,106*sat(tagged->hp/tagged->maxHP),2,orange);}
        }
        int row=0;for(auto it=g.feed.rbegin();it!=g.feed.rend()&&row<3;++it){if(g.gameTime-it->at>7)break;
            sprintf_s(buf,"%s  >  %s",callsign(it->by),callsign(it->victim));box(W-273,24+row*27.f,247,25,panel);txt(W-263,26+row*27.f,18,buf,it->by==0?lime:white);++row;}
        float outside=len(flat(g.player.p))-g.radius();if(g.gameTime>Game::closeAt-5&&!g.observing()){
            if(g.gameTime<Game::closeAt)sprintf_s(buf,"SURGE IN %.0f",std::ceil(Game::closeAt-g.gameTime));
            else if(outside>0){float angle=std::remainder(std::atan2(-g.player.p.x,-g.player.p.z)-g.yaw,2*pi);
                sprintf_s(buf,"OUTSIDE  //  CENTER %s %.0f M",std::abs(angle)>2.3f?"BEHIND":angle>.45f?"RIGHT":angle<-.45f?"LEFT":"AHEAD",std::ceil(outside));}
            else sprintf_s(buf,"SURGE  //  SAFE RADIUS %.0f M",g.radius());
            box(26,88,314,29,panel);txt(38,93,16,buf,outside>0?orange:dim);}
        if(g.observing()){box(cx-216,H-92,432,64,panel);sprintf_s(buf,"SPECTATING  /  %s",callsign(g.watch));
            txt(cx-202,H-86,24,buf,lime);sprintf_s(buf,"PLACED #%d   FIRE / WHEEL : NEXT",g.table[0].place);txt(cx-202,H-56,17,buf,dim);}
    }
    if(!g.observing())for (int sign : {-1, 1}) {
        box(cx + sign * gap - (sign < 0 ? 7 : 0), cy - 1, 7, 2, white);
        box(cx - 1, cy + sign * gap - (sign < 0 ? 7 : 0), 2, 7, white);
        if (g.hit)
            for (int k = 0; k < 5; k++) {
                box(cx + sign * (9.f + k), cy + 9 + k, 2, 2, lime);
                box(cx + sign * (9.f + k), cy - 9 - k, 2, 2, lime);
            }
    }
    if (g.hurt&&!g.observing()) {
        float a = g.damageAngle;
        for(int j=-8;j<=8;j++){float b=a+j*.041f;
            box(cx+std::sin(b)*72-2,cy-std::cos(b)*72-2,4,3,{1,.29f,.10f,sat(g.hurt*2)*(1-.078f*std::abs(j))});}
        for(int j=0;j<12;j++){float alpha=g.hurt*.19f*(1-j/12.f);box(j*4.f,0,4,H,{.56f,.09f,.033f,alpha});box(W-4-j*4.f,0,4,H,{.56f,.09f,.033f,alpha});}
    }
    box(26, 24, 314, 61, panel);
    box(26, 24, 4, 61, lime);
    txt(42, 29, 16, royale?"YARD ROYALE    //    SOLO":"RELAY 09     //     INCURSION", dim);
    if(royale)sprintf_s(buf,"ALIVE %d / 5    FRAGS %d",g.remaining,g.kills);
    else sprintf_s(buf, "%02d / 04     HOSTILES %02zu", g.wave, g.enemies.size());
    txt(42, 51, 22, buf, white);
    if(g.observing())return;
    box(26, H - 90, 302, 66, panel);
    txt(42, H - 85, 16, "VITALS          PLATING", dim);
    sprintf_s(buf, "%03d    /    %03d", (int)std::ceil(g.health), (int)g.armor);
    txt(41, H - 65, 28, buf, white);
    box(27, H - 27, 298 * g.health / 100, 3, lime);
    if(royale){box(27,H-113,182,19,panel);txt(37,H-112,14,g.dashWait>0?"DODGE  /  RECHARGING":"DODGE  /  READY",g.dashWait>0?dim:lime);
        box(27,H-95,182*(1-sat(g.dashWait/1.1f)),2,lime);}
    box(W - 307, H - 90, 281, 66, panel);
    txt(W - 293, H - 84, 16, g.reload > 0 ? "CYCLING MAGAZINE" : guns[g.gun].name, lime);
    sprintf_s(buf, "%02d   /   %03d", g.mag[g.gun], g.reserve[g.gun]);
    txt(W - 295, H - 66, 32, buf, white);
    if (g.waveBanner > 0 || g.intermission > 0) {
        sprintf_s(buf, royale?"LAST ONE STANDING":g.intermission > 0 ? "SECTOR CLEAR" : "INCURSION   /   %02d", g.wave);
        box(cx-121,86,242,32,{.036f,.049f,.053f,.74f});txt(cx-105,92,19,buf,white);
    }
}
} // namespace dc
