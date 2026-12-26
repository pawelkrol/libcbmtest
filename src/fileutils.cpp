// Copyright © 2026 Paweł Król

#include "cbmtest/fileutils.h"

#include <cstddef>
#include <cstdlib>

#include <fstream>
#include <ios>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/detail/classification.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/core/addressof.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/iterator/iterator_facade.hpp>
#include <boost/system/detail/error_code.hpp>

namespace fs = boost::filesystem;

void fail(const std::string& msg) {
  std::cerr << "Error: " << msg << std::endl;
  exit(1);
}

bool file_exists(fs::path file) {
  bool result = false;
  std::fstream fs(file, std::fstream::in);
  if (fs.good()) {
    result = true;
  }
  fs.close();
  return result;
}

std::string file_extension(fs::path file) {
  return file.extension().string();
}

std::string file_name(fs::path file) {
  return file.filename().string();
}

std::string file_path(fs::path file) {
  return fs::absolute(file).string();
}

std::optional<fs::path> find_shared_resource(const fs::path& relative_path) {
  std::vector<fs::path> data_dirs;

  // 1. User-specific data directory ("$XDG_DATA_HOME" or "~/.local/share"):
  const char *xdg_home = std::getenv("XDG_DATA_HOME");
  if (xdg_home && *xdg_home) {
    fs::path dir(xdg_home);
    if (dir.is_absolute()) {
      data_dirs.push_back(std::move(dir));
    }
  } else {
    const char *home = std::getenv("HOME");
    if (home && *home) {
      fs::path dir(home);
      if (dir.is_absolute()) {
        data_dirs.push_back(dir / ".local" / "share");
      }
    }
  }

  // 2. System-wide data directories ("$XDG_DATA_DIRS" or "/usr/local/share:/usr/share"):
  const char* xdg_dirs_env = std::getenv("XDG_DATA_DIRS");
  std::string_view dirs_view = (xdg_dirs_env && *xdg_dirs_env) ? xdg_dirs_env : "/usr/local/share:/usr/share";

  std::vector<std::string> tokens;
  boost::split(tokens, dirs_view, boost::is_any_of(":"));
  for (const auto& token : tokens) {
    if (!token.empty()) {
      fs::path dir(token);
      if (dir.is_absolute()) {
        data_dirs.push_back(std::move(dir));
      }
    }
  }

  // 3. Search each directory in priority order:
  boost::system::error_code ec;
  for (const auto& base : data_dirs) {
    fs::path candidate = base / relative_path;
    if (fs::is_regular_file(candidate, ec)) {
      return candidate;
    }
  }

  return std::nullopt;
}

std::ifstream open_file(const std::string& path) {
  std::ifstream ifs(path, std::ios::in | std::ios::binary);
  if (!ifs.is_open()) {
    fail(std::string("Unable to open file: ") + path);
  }
  return ifs;
}

std::tuple<std::unique_ptr<std::byte[]>, std::size_t> read_file(fs::path file) {
  std::string full_path = file_path(file);
  std::ifstream ifs = open_file(full_path);
  const std::size_t& size = fs::file_size(full_path);
  std::byte *data = new std::byte[size];
  ifs.read(reinterpret_cast<char *>(data), size);
  ifs.close();
  return std::make_tuple(std::unique_ptr<std::byte[]>(std::move(data)), size);
}

std::string_view trim(std::string_view sv) noexcept {
  const auto first = sv.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos) {
    return {};
  }
  const auto last = sv.find_last_not_of(" \t\r\n");
  return sv.substr(first, last - first + 1);
}

void unlink_file(fs::path file) {
  std::string full_path = file_path(file);
  fs::remove(full_path);
}

void write_file(fs::path file, std::byte *data, std::streamsize size) {
  std::string full_path = fs::absolute(file).string();
  std::ofstream ofs(full_path, std::ios::out | std::ios::binary);
  if (!ofs.is_open()) {
    fail(std::string("Unable to open file: ") + full_path);
  }
  ofs.write(reinterpret_cast<char *>(data), size);
  ofs.close();
}
