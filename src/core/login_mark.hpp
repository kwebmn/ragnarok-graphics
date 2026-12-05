#pragma once

#include <cstddef>
#include <cstdint>

#include "core/settings/strings.hpp"

namespace uagfx::loginmark {

// 3.0.24-beta.139 (the owner 5.12 «делай» on «своя метка клиента для сервера»): uaRO Graphics marks the game's map
// login (0x009b, 26 bytes) the way BornRok ("BRK") and uOK210 ("UOK") mark theirs (uAthena
// clif_parse_WantToConnection), in the padding the server never reads: bytes 13-15 "UAG", byte 16 the capabilities
// (bit 1: byte 8 is the interface's language), byte 8 the language by the server's list, bytes 2-3 the version.
// The server of 5.12 reads only "BRK" and "UOK": the mark changes nothing until it reads "UAG" too.
constexpr size_t kLoginSize = 26;
constexpr uint8_t kLangBit = 2;

int langIndex(settings::Lang l);            // the server's fixed list (script.c lang_info): 1 en, 2 uk, 3 ru
uint16_t versionWord(const char* version);  // "3.0.24-beta.138" -> 3024 (major*1000 + minor*100 + patch); 0 unknown

// p: what the game sends. True when it starts with the map login, now marked (lang 0: no language told)
bool mark(uint8_t* p, size_t n, int lang, uint16_t version);

}  // namespace uagfx::loginmark
