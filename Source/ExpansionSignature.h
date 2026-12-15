#pragma once
#include <cstddef>
#include <cstdint>

namespace reborn::ExpansionSignature {
// SHA-256 digest of the original manifest bytes and a detached RSA PKCS#1 v1.5 signature.
bool verify(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* digest,
            const std::uint8_t* signature, std::size_t signatureSize);
}
