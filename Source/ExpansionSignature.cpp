#include "ExpansionSignature.h"

#if defined(__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
 #include <Security/Security.h>
#elif defined(_WIN32)
 #include <windows.h>
 #include <bcrypt.h>
 #include <wincrypt.h>
#else
 #include <openssl/evp.h>
 #include <openssl/rsa.h>
 #include <openssl/x509.h>
#endif

namespace reborn::ExpansionSignature {
bool verify(const std::uint8_t* key, std::size_t keySize, const std::uint8_t* digest,
            const std::uint8_t* signature, std::size_t signatureSize) {
    if (key == nullptr || keySize == 0 || keySize > 2048 || digest == nullptr
        || signature == nullptr || signatureSize < 256 || signatureSize > 1024)
        return false;

   #if defined(__APPLE__)
    const void* names[] = {kSecAttrKeyType, kSecAttrKeyClass};
    const void* values[] = {kSecAttrKeyTypeRSA, kSecAttrKeyClassPublic};
    auto attributes = CFDictionaryCreate(nullptr, names, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    auto der = CFDataCreate(nullptr, key, static_cast<CFIndex>(keySize));
    auto publicKey = attributes && der ? SecKeyCreateWithData(der, attributes, nullptr) : nullptr;
    if (attributes) CFRelease(attributes);
    if (der) CFRelease(der);
    if (!publicKey) return false;

    auto hash = CFDataCreate(nullptr, digest, 32);
    auto sig = CFDataCreate(nullptr, signature, static_cast<CFIndex>(signatureSize));
    const bool valid = hash && sig && SecKeyGetBlockSize(publicKey) == signatureSize
        && SecKeyVerifySignature(publicKey, kSecKeyAlgorithmRSASignatureDigestPKCS1v15SHA256,
                                 hash, sig, nullptr);
    if (sig) CFRelease(sig);
    if (hash) CFRelease(hash);
    CFRelease(publicKey);
    return valid;
   #elif defined(_WIN32)
    CERT_PUBLIC_KEY_INFO* info = nullptr;
    DWORD decodedSize = 0;
    if (!CryptDecodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, key, static_cast<DWORD>(keySize),
                             CRYPT_DECODE_ALLOC_FLAG, nullptr, &info, &decodedSize))
        return false;
    BCRYPT_KEY_HANDLE publicKey = nullptr;
    const auto imported = CryptImportPublicKeyInfoEx2(X509_ASN_ENCODING, info, 0, nullptr, &publicKey);
    LocalFree(info);
    if (!imported) return false;

    BCRYPT_PKCS1_PADDING_INFO padding{BCRYPT_SHA256_ALGORITHM};
    const auto result = BCryptVerifySignature(publicKey, &padding, const_cast<PUCHAR>(digest), 32,
        const_cast<PUCHAR>(signature), static_cast<ULONG>(signatureSize), BCRYPT_PAD_PKCS1);
    BCryptDestroyKey(publicKey);
    return result == 0;
   #else
    const auto* cursor = key;
    EVP_PKEY* publicKey = d2i_PUBKEY(nullptr, &cursor, static_cast<long>(keySize));
    if (!publicKey) return false;
    EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(publicKey, nullptr);
    const bool valid = cursor == key + keySize && ctx && EVP_PKEY_base_id(publicKey) == EVP_PKEY_RSA
        && EVP_PKEY_verify_init(ctx) > 0
        && EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PADDING) > 0
        && EVP_PKEY_CTX_set_signature_md(ctx, EVP_sha256()) > 0
        && EVP_PKEY_verify(ctx, signature, signatureSize, digest, 32) == 1;
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(publicKey);
    return valid;
   #endif
}
}
