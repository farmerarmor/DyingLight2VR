#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
inline uint64_t ControllerMilliseconds(){return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
struct ControllerButtons {
 struct Hand {bool active{},primary{},secondary{},stickClick{},menu{},secondaryAvailable{true},menuAvailable{true};float trigger{},squeeze{},x{},y{};};
 Hand hand[2];uint64_t sampledMs{};bool motionMode{},physicalBlock{};
};
