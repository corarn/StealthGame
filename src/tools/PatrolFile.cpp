#include "PatrolFile.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

#include "ToolText.h"

namespace patrol_tool {
namespace {

constexpr int kFileVersion = 1;

// 小数2けたに丸め、うしろの余分な 0 を消す。小数点のすぐ後ろの 0 は残し、
// 整数でも小数だとわかるようにする。
// 例: -36.2f → "-36.2"、2.0f → "2.0"、1.255f → "1.26"、-0.001f → "0.0"
std::string FormatNumber(float value) {
  double rounded = std::round(static_cast<double>(value) * 100.0) / 100.0;
  if (rounded == 0.0) rounded = 0.0;  // -0.0 を "0.0" にする

  char buffer[64] = {};
  std::snprintf(buffer, sizeof(buffer), "%.2f", rounded);

  std::string text = buffer;
  while (text.size() >= 2 && text.back() == '0' &&
         text[text.size() - 2] != '.') {
    text.pop_back();
  }
  return text;
}

LoopMode ParseLoop(const std::string& text) {
  if (text == "cycle") return LoopMode::kCycle;
  if (text == "pingpong") return LoopMode::kPingPong;
  throw std::runtime_error("loop must be \"cycle\" or \"pingpong\", but was \"" +
                           text + "\"");
}

Vector3 ReadVector3(const nlohmann::json& array) {
  if (!array.is_array() || array.size() != 3) {
    throw std::runtime_error("pos must be an array of 3 numbers");
  }
  return Vector3(array.at(0).get<float>(), array.at(1).get<float>(),
                 array.at(2).get<float>());
}

Point ReadPoint(const nlohmann::json& point_json) {
  Point point;
  point.pos = ReadVector3(point_json.at("pos"));
  point.wait_sec = point_json.value("waitSec", 0.0f);
  if (point_json.contains("lookYawDeg")) {
    point.has_look_yaw = true;
    point.look_yaw_deg = point_json.at("lookYawDeg").get<float>();
  }
  return point;
}

Route ReadRoute(const nlohmann::json& route_json) {
  Route route;
  route.name = route_json.at("name").get<std::string>();
  route.loop = ParseLoop(route_json.at("loop").get<std::string>());
  for (const nlohmann::json& point_json : route_json.at("points")) {
    route.points.push_back(ReadPoint(point_json));
  }
  return route;
}

// 見本の形どおり、点1つを1行に書く。nlohmann::json の dump だと、pos の数が
// 1つずつ別の行になって縦に長くなるため、自分で並べる。
std::string WriteJsonText(const std::vector<Route>& routes) {
  std::ostringstream out;
  out << "{\n";
  out << "  \"version\": " << kFileVersion << ",\n";
  out << "  \"patrols\": [";

  for (size_t route_index = 0; route_index < routes.size(); ++route_index) {
    const Route& route = routes[route_index];
    out << (route_index == 0 ? "\n" : ",\n");

    // 名前に " や \ が入っても壊れない JSON にするため、文字列の書き出しだけは
    // nlohmann::json に任せる。
    out << "    { \"name\": " << nlohmann::json(route.name).dump()
        << ", \"loop\": \"" << ToString(route.loop) << "\",\n";
    out << "      \"points\": [";

    for (size_t point_index = 0; point_index < route.points.size();
         ++point_index) {
      const Point& point = route.points[point_index];
      out << (point_index == 0 ? "\n" : ",\n");
      out << "        { \"pos\": [" << FormatNumber(point.pos.x) << ", "
          << FormatNumber(point.pos.y) << ", " << FormatNumber(point.pos.z)
          << "], \"waitSec\": " << FormatNumber(point.wait_sec);
      if (point.has_look_yaw) {
        out << ", \"lookYawDeg\": " << FormatNumber(point.look_yaw_deg);
      }
      out << " }";
    }

    out << (route.points.empty() ? "]" : "\n      ]") << " }";
  }

  out << (routes.empty() ? "]\n" : "\n  ]\n");
  out << "}\n";
  return out.str();
}

}  // namespace

const char* ToString(LoopMode loop) {
  switch (loop) {
    case LoopMode::kCycle:
      return "cycle";
    case LoopMode::kPingPong:
      return "pingpong";
  }
  return "cycle";
}

bool LoadFile(const std::string& path, std::vector<Route>* routes,
              std::string* message) {
  std::error_code error_code;
  if (!std::filesystem::exists(path, error_code)) {
    routes->clear();
    *message = path + U8(u8" はまだ無いので、空から始めます");
    return true;
  }

  std::ifstream file(path);
  if (!file) {
    *message = path + U8(u8" を開けませんでした");
    return false;
  }

  try {
    const nlohmann::json root = nlohmann::json::parse(file);

    const int version = root.at("version").get<int>();
    if (version != kFileVersion) {
      throw std::runtime_error("version " + std::to_string(version) +
                               " is not supported");
    }

    // 全部読めてから routes を入れ替える。途中で失敗したときに、半分だけ
    // 読んだ道で上書きしないため。
    std::vector<Route> loaded_routes;
    for (const nlohmann::json& route_json : root.at("patrols")) {
      loaded_routes.push_back(ReadRoute(route_json));
    }

    *routes = std::move(loaded_routes);
    *message = path + U8(u8" を読み込みました（道 ") +
               std::to_string(routes->size()) + U8(u8" 本）");
    return true;
  } catch (const std::exception& exception) {
    *message = path + U8(u8" を読めませんでした：") + exception.what();
    return false;
  }
}

bool SaveFile(const std::string& path, const std::vector<Route>& routes,
              std::string* message) {
  try {
    const std::filesystem::path file_path = path;
    const std::filesystem::path temp_path = file_path.string() + ".tmp";

    if (file_path.has_parent_path()) {
      std::filesystem::create_directories(file_path.parent_path());
    }

    {
      // binary で開き、改行を "\n" のまま書く（git で見たときに、どの PC で
      // 保存しても同じ形になるように）。
      std::ofstream file(temp_path, std::ios::binary | std::ios::trunc);
      if (!file) {
        *message = temp_path.string() + U8(u8" を書けませんでした");
        return false;
      }
      file << WriteJsonText(routes);
      if (!file) {
        *message = temp_path.string() + U8(u8" を書いている途中で失敗しました");
        return false;
      }
    }

    // MSVC の std::filesystem::rename は、置き換え先があっても上書きする。
    std::filesystem::rename(temp_path, file_path);

    *message = path + U8(u8" に保存しました（道 ") +
               std::to_string(routes.size()) + U8(u8" 本）");
    return true;
  } catch (const std::exception& exception) {
    *message = path + U8(u8" に保存できませんでした：") + exception.what();
    return false;
  }
}

}  // namespace patrol_tool
