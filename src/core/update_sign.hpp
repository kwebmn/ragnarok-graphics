#pragma once
#include <string>
#include <vector>

#include "core/ed25519.hpp"

namespace uagfx::update {

// 3.0.29-beta.47 (the audit's task 10): a branch's update.ini is signed - its last section "[sign]", "sig = <128 hex
// digits>", an Ed25519 signature of every byte before that line (tools/release_ini.py; an older settings app passes the
// section over). The settings app takes update.ini from GitHub only so: whoever can write to the repository but has no
// key of ours cannot give the players a program of his own.
bool signedBy(const std::string& text, const std::vector<ed25519::Key>& keys);
// The keys the settings app believes (core/update_keys)
const std::vector<ed25519::Key>& ourKeys();

}  // namespace uagfx::update
