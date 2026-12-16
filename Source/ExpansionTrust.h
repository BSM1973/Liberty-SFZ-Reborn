#pragma once
#include <juce_cryptography/juce_cryptography.h>
#include "ExpansionSignature.h"
#include "RebornPublisherKey.h"

namespace reborn {
struct ExpansionTrust {
    static constexpr auto demoDigest = "b38f2dd906b07412783ca8f986f2ab2c2cef0d2561dd032deb239e154a5c6fa7";
    static bool accepts(const juce::String& id, const juce::MemoryBlock& manifest,
                        const juce::MemoryBlock& signature) {
        const juce::SHA256 hash(manifest);
        if (signature.isEmpty())
            return id == "glass-studio"
                && hash.toHexString() == demoDigest;

        const auto digest = hash.getRawData();
        return ExpansionSignature::verify(publisherKey + 1, sizeof(publisherKey) - 1,
            static_cast<const std::uint8_t*>(digest.getData()),
            static_cast<const std::uint8_t*>(signature.getData()), signature.getSize());
    }
};
}
