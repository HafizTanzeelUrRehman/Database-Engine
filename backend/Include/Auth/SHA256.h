#pragma once

#include <string>
#include <vector>
#include <random>
#include <sstream>
#include <iomanip>

namespace Auth {

// Computes SHA-256 hash of input string and returns lowercase hex string
std::string compute_sha256(const std::string& input);

// Generates a cryptographically random hex salt string
std::string generate_salt(size_t byte_length = 16);

// Generates a random session token
std::string generate_session_token(size_t byte_length = 32);

} // namespace Auth
