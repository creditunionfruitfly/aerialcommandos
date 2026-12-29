#pragma once
#include <engine/input/input.hpp>

// Each logical axis reads its own component of the same physical stick.
// RaySynapse reports up as positive. Pushing the stick forward lowers the nose.
enum class Do {
    pitch, roll, yaw, throttle, guns, missile, orange, flares, lock, free_look,
    camera, reset, gear, brakes, flaps, trim, pause, squad
};

inline std::vector<engine::input::Action> actions() {
    using namespace engine::input;
    return {
        {Do::pitch, "pitch", Type::stick, {wasd, Pad::leftStick, Touch::stick}},
        {Do::roll, "roll", Type::stick, {wasd, Pad::leftStick, Touch::stick}},
        {Do::yaw, "yaw", Type::axis, {pair(Key::q, Key::e), pair(Pad::leftBumper, Pad::rightBumper)}},
        {Do::throttle, "throttle", Type::axis, {pair(Key::leftControl, Key::leftShift), pair(Key::x, Key::leftShift), pair(Pad::leftTrigger, Pad::rightTrigger)}},
        {Do::guns, "guns", Type::button, {Key::space, Pad::south, Touch::button1}},
        {Do::missile, "missile", Type::button, {Key::v, Pad::east}},
        {Do::orange, "orange", Type::button, {Key::g, Pad::west}},
        {Do::flares, "flares", Type::button, {Key::f, Pad::down}},
        {Do::lock, "lock", Type::button, {Key::t, Pad::north}},
        {Do::free_look, "free_look", Type::button, {Key::c, Pad::rightStickUp, Pad::rightStickDown, Pad::rightStickLeft, Pad::rightStickRight}},
        {Do::camera, "camera", Type::button, {Key::z, Pad::up}},
        {Do::reset, "reset", Type::button, {Key::r}},
        {Do::gear, "gear", Type::button, {Key::l, Pad::left}},
        {Do::brakes, "brakes", Type::button, {Key::b, Pad::right}},
        {Do::flaps, "flaps", Type::axis, {pair(Key::digit1, Key::digit2)}},
        {Do::trim, "trim", Type::axis, {pair(Key::digit3, Key::digit4)}},
        {Do::pause, "pause", Type::button, {Key::escape, Pad::start}},
        {Do::squad, "squad", Type::button, {Key::tab, Pad::select}},
    };
}
