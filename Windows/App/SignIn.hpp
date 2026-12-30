#pragma once
namespace win::signin {
enum class State { Portable, Off, On, Conflict };
State state();
bool set(bool enabled);
} // namespace win::signin
