// Copyright © 2026 Paweł Król

#pragma once

#include <cstddef>

#include <ios>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>

#include <boost/filesystem/path.hpp>

void fail(const std::string&);

bool file_exists(boost::filesystem::path);

std::string file_extension(boost::filesystem::path);

std::string file_name(boost::filesystem::path);

std::string file_path(boost::filesystem::path);

std::optional<boost::filesystem::path> find_shared_resource(const boost::filesystem::path& relative_path);

std::ifstream open_file(const std::string& file);

std::tuple<std::unique_ptr<std::byte[]>, std::size_t> read_file(boost::filesystem::path);

std::string_view trim(std::string_view sv) noexcept;

void unlink_file(boost::filesystem::path);

void write_file(boost::filesystem::path, std::byte *, std::streamsize);
