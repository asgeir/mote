#pragma once

#include <sol/sol.hpp>

#include <exception>
#include <utility>

namespace mote {

/// The method running now, as "camera:pan", for its messages; null outside one.
inline const char *&running_method()
{
    thread_local const char *name = nullptr;
    return name;
}

namespace method_detail {

[[noreturn]] inline void not_on(sol::this_state state, const char *name)
{
    luaL_error(state, "%s is a method: call it with a colon, as %s(...)", name, name);
    std::terminate(); // not reached
}

/// Sets running_method for the call, and puts it back after, as luaL_error unwinds too
/// (design 0006, "Prior art", the spike).
class Running
{
public:
    explicit Running(const char *name) : m_before(running_method()) { running_method() = name; }
    ~Running() { running_method() = m_before; }
    Running(const Running &) = delete;
    Running &operator=(const Running &) = delete;

private:
    const char *m_before;
};

template <typename T, typename F, typename R, typename Self, typename... A>
auto wrap(const char *name, F f, [[maybe_unused]] R (F::*call)(Self, A...) const)
{
    return [name, f = std::move(f)](sol::this_state state, const sol::object &self,
                                    A... args) -> R {
        if (!self.is<T>())
            not_on(state, name);
        const Running running(name);
        return f(self.as<T &>(), std::forward<A>(args)...);
    };
}

} // namespace method_detail

/// A method of the usertype T, bound as `type["pan"] = method<Camera>("camera:pan", ...)`
/// (design 0073): `f` takes T& first, as sol2's methods do, but the method checks the
/// object it was called on itself. `camera.pan(...)`, with a dot, or a call on another
/// object then fails naming the method, where sol2 would name only C++ types.
template <typename T, typename F>
auto method(const char *name, F f)
{
    return method_detail::wrap<T>(name, std::move(f), &F::operator());
}

} // namespace mote
