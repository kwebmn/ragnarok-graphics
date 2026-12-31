#pragma once
#include <string>

// 3.0.29-beta.56: how wide the interface's own face (third_party/plex, IBM Plex Sans) sets a line - by its files'
// letters and their steps, no kerning. For the tests that ask whether words have room in each language
namespace plexface {

float width(const std::string& utf8, float px, bool bold);

}  // namespace plexface
