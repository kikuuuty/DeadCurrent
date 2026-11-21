#pragma once
#include "presentation.hpp"
#include <windows.h>
#include <stdexcept>
namespace dc::test {
// Exercise the same message pump and menu handler as a player. A successful
// GPU readback alone cannot tell whether the HWND is still on the desktop.
struct DisplayCheck {
    static constexpr UINT keys[]={VK_DOWN,VK_RETURN,VK_RIGHT,VK_RIGHT,VK_RETURN,VK_RIGHT,
                                  VK_DOWN,VK_RETURN,VK_RETURN,VK_ESCAPE,VK_RETURN,VK_ESCAPE};
    static bool afterPresent(HWND hwnd,const Game& g,int frame){
        if(!IsWindowVisible(hwnd)||IsIconic(hwnd))
            throw std::runtime_error("Display check: game window hidden after menu action "+std::to_string(frame));
        RECT r{};GetClientRect(hwnd,&r);
        if(frame>=3&&frame<=6){
            constexpr int expectedW[]={1920,2560,960,1280},expectedH[]={1080,1440,540,720};
            if(g.mode!=Mode::Settings||r.right!=expectedW[frame-3]||r.bottom!=expectedH[frame-3])
                throw std::runtime_error("Display check: incorrect Calibration client size");
        }
        if(frame==8||frame==9){
            if((g.cfg[Fullscreen]!=0)!=(frame==8)||g.mode!=Mode::Settings)
                throw std::runtime_error("Display check: borderless round trip failed");
        }
        if((frame==10&&g.mode!=Mode::Title)||(frame==11&&g.mode!=Mode::Playing)||(frame==12&&g.mode!=Mode::Paused))
            throw std::runtime_error("Display check: menu input lost after resize");
        if(frame>=int(std::size(keys)))return true;
        if (!PostMessageW(hwnd, WM_KEYDOWN, keys[frame], 1) ||
            !PostMessageW(hwnd, WM_KEYUP, keys[frame], 0xc0000001))
            throw std::runtime_error("Display check: could not queue keystroke");
        return false;
    }
};
}
