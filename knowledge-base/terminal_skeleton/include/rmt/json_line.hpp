#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace rmt {

[[nodiscard]] std::string escapeJson(std::string_view input);

class JsonLine {
 public:
  JsonLine& add(std::string key, std::string value);
  JsonLine& add(std::string key, const char* value);

  [[nodiscard]] std::string serialize() const;
  void appendTo(const std::filesystem::path& path) const;

 private:
  std::vector<std::pair<std::string, std::string>> fields_;
};

}  // namespace rmt
