// Python calls for generated programs. Link with -lws2_32 on Windows (the driver adds it).
#pragma once
#include "pybridge.hpp"
#include "rt_value.hpp"

namespace scrub::rt {

inline PyBridge& py_bridge() {
  static PyBridge bridge = PyBridge::from_env();
  return bridge;
}
inline void py_import_file(const std::string& alias, const std::string& path) { py_bridge().import_file(alias, path); }
inline void py_import_module(const std::string& alias, const std::string& module) { py_bridge().import_module(alias, module); }
inline Value py_call(const std::string& alias, const std::string& fn, std::vector<Value> args) {
  return py_bridge().call(alias, fn, std::move(args));
}

}  // namespace scrub::rt
