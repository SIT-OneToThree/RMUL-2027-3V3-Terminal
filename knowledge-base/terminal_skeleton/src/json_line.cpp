#include "rmt/json_line.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace rmt {

std::string escapeJson(std::string_view input) {
  std::ostringstream out;
  for (const char ch : input) {
    const auto byte = static_cast<unsigned char>(ch);
    switch (ch) {
      case '"':
        out << "\\\"";
        break;
      case '\\':
        out << "\\\\";
        break;
      case '\b':
        out << "\\b";
        break;
      case '\f':
        out << "\\f";
        break;
      case '\n':
        out << "\\n";
        break;
      case '\r':
        out << "\\r";
        break;
      case '\t':
        out << "\\t";
        break;
      default:
        if (byte < 0x20U) {
          out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
              << static_cast<unsigned int>(byte) << std::dec;
        } else {
          out << ch;
        }
        break;
    }
  }
  return out.str();
}

JsonLine& JsonLine::add(std::string key, std::string value) {
  fields_.emplace_back(std::move(key), std::move(value));
  return *this;
}

JsonLine& JsonLine::add(std::string key, const char* value) {
  return add(std::move(key), std::string(value == nullptr ? "" : value));
}

std::string JsonLine::serialize() const {
  std::ostringstream out;
  out << '{';
  for (std::size_t i = 0; i < fields_.size(); ++i) {
    if (i != 0U) {
      out << ',';
    }
    out << '"' << escapeJson(fields_[i].first) << "\":\"" << escapeJson(fields_[i].second)
        << '"';
  }
  out << '}';
  return out.str();
}

void JsonLine::appendTo(const std::filesystem::path& path) const {
  std::ofstream file(path, std::ios::app);
  if (!file) {
    throw std::runtime_error("cannot open JSONL log: " + path.string());
  }
  file << serialize() << '\n';
  file.flush();
}

}  // namespace rmt
