// Checks cat/crypt/tunnel/PortableCiphers.hpp against the standards' own examples, then its padding.
//     cmake --build <build folder> --target ciphers_test && <build folder>/ciphers_test
#include <cat/crypt/tunnel/PortableCiphers.hpp>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using Bytes = std::vector<uint8_t>;
int failed = 0;

Bytes Hex(const std::string& text) {
    Bytes bytes;
    for (size_t i = 0; i + 1 < text.size(); i += 2) {
        bytes.push_back(static_cast<uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
    }
    return bytes;
}

void Check(const char* what, bool right) {
    std::printf("%s: %s\n", right ? "ok" : "FAILED", what);
    failed += !right;
}

Bytes Hash(const std::string& text) {
    Bytes digest(32);
    rb4pc::Sha256 hash;
    for (const char c : text) { // in the smallest pieces
        hash.Add(&c, 1);
    }
    hash.Finish(digest.data());
    return digest;
}

Bytes Mac(const Bytes& key, const std::string& first, const std::string& second) {
    Bytes mac(32);
    rb4pc::HmacSha256(key.data(), key.size(), first.data(), first.size(), second.data(), second.size(), mac.data());
    return mac;
}

} // namespace

int main() {
    // FIPS 180-4
    Check("SHA-256 of nothing", Hash("") == Hex("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
    Check("SHA-256 of abc", Hash("abc") == Hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    Check("SHA-256 of two blocks", Hash("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
                                       Hex("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
    Check("SHA-256 of a million", Hash(std::string(1000000, 'a')) ==
                                      Hex("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
    // RFC 4231, cases 1 and 2
    Check("HMAC 1", Mac(Bytes(20, 0x0b), "Hi ", "There") ==
                        Hex("b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"));
    Check("HMAC 2", Mac({'J', 'e', 'f', 'e'}, "what do ya want ", "for nothing?") ==
                        Hex("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));
    // SP 800-38A, F.2.1: AES-128-CBC
    const Bytes key = Hex("2b7e151628aed2a6abf7158809cf4f3c");
    const Bytes iv = Hex("000102030405060708090a0b0c0d0e0f");
    const Bytes plain = Hex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
                            "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710");
    const Bytes cipher = Hex("7649abac8119b246cee98e9b12e9197d5086cb9b507219ee95db113a917678b2"
                             "73bed6b8e3c1743b7116e69e222295163ff1caa1681fac09120eca307586e1a7");
    Bytes buffer = plain;
    buffer.resize(plain.size() + 16);
    uint32_t size = static_cast<uint32_t>(plain.size());
    Check("AES encrypts", rb4pc::AesCbcEncrypt(key.data(), iv.data(), buffer.data(), static_cast<uint32_t>(buffer.size()), size) &&
                              size == buffer.size() && std::equal(cipher.begin(), cipher.end(), buffer.begin()));
    Check("AES decrypts", rb4pc::AesCbcDecrypt(key.data(), iv.data(), buffer.data(), size) && size == plain.size() &&
                              std::equal(plain.begin(), plain.end(), buffer.begin()));
    // The padding, for every size, and a buffer without room for it
    bool all = true;
    for (uint32_t length = 0; length < 100; ++length) {
        Bytes message(length + 16);
        for (uint32_t i = 0; i < length; ++i) {
            message[i] = static_cast<uint8_t>(i * 7 + length);
        }
        const Bytes before(message.begin(), message.begin() + length);
        uint32_t bytes = length;
        all &= rb4pc::AesCbcEncrypt(key.data(), iv.data(), message.data(), static_cast<uint32_t>(message.size()), bytes);
        all &= bytes == length / 16 * 16 + 16;
        all &= rb4pc::AesCbcDecrypt(key.data(), iv.data(), message.data(), bytes) && bytes == length;
        all &= std::equal(before.begin(), before.end(), message.begin());
        bytes = length;
        all &= !rb4pc::AesCbcEncrypt(key.data(), iv.data(), message.data(), length / 16 * 16 + 15, bytes);
    }
    Check("padding", all);
    size = 15;
    Check("a wrong size is refused", !rb4pc::AesCbcDecrypt(key.data(), iv.data(), buffer.data(), size));
    return failed ? 1 : 0;
}
