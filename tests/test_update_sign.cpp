#include <string>

#include "core/update_keys.hpp"
#include "core/update_sign.hpp"
#include "ed25519_sign.hpp"
#include "test.hpp"

using namespace uagfx;

// The tests' own key in place of core/update_keys.cpp's (the linker takes this one, the library's file stays out)
const std::vector<ed25519::Key>& uagfx::update::ourKeys() {
    static const std::vector<ed25519::Key> keys = {fixture::testSigner().key};
    return keys;
}

namespace {

std::string unhex(const std::string& h) {
    std::string s;
    for (size_t i = 0; i + 1 < h.size(); i += 2) s += char(std::stoi(h.substr(i, 2), nullptr, 16));
    return s;
}

template <class A>
A bytes(const std::string& h) {
    A a{};
    const std::string s = unhex(h);
    CHECK_EQ(s.size(), a.size());
    for (size_t i = 0; i < a.size() && i < s.size(); ++i) a[i] = uint8_t(s[i]);
    return a;
}

std::string messageOf(int n) {
    std::string m;
    for (int i = 0; i < n; ++i) m += char((i * 31 + n) & 255);
    return m;
}

}  // namespace

// RFC 8032, 7.1: the first three - the seed's public key, the signature of the message
TEST(ed25519_the_standards_own_examples) {
    struct Row {
        const char *seed, *key, *message, *signature;
    };
    const Row rows[] = {
        {"9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
         "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", "",
         "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
         "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b"},
        {"4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
         "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", "72",
         "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
         "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00"},
        {"c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7",
         "fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025", "af82",
         "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
         "18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a"},
    };
    for (const Row& r : rows) {
        const fixture::Signer signer(bytes<std::array<uint8_t, 32>>(r.seed));
        const std::string message = unhex(r.message);
        const ed25519::Signature s = bytes<ed25519::Signature>(r.signature);
        CHECK(signer.key == bytes<ed25519::Key>(r.key));
        CHECK(signer.sign(message) == s);
        CHECK(ed25519::verify(s, message, signer.key));
    }
}

// OpenSSL's signatures of messages about SHA-512's block; one bit elsewhere - in the signature, the key or the
// message - and none is right
TEST(ed25519_reads_openssls_signatures) {
    struct Row {
        int size;
        const char *key, *signature;
    };
    const Row rows[] = {
        {1, "186ccf2dfe5c022a15f9b44c16c9af4af835a0ecd3c65edf9a479861ccb4e344",
         "810fa176792398640508b8b36c954b53eeb27be1722b1e336740e04fb58566ed"
         "185bf4731c75228abaa35b4492c73d22aafb52737c79f593bcdffd48f62c4d03"},
        {111, "d884e4e3116bee26ff2f65aa6e8827873d6094b0b680b95b2a764b8ee078aefa",
         "3526c4fe49dd6df84de267a6c09fa100f3a4cfc2f7bd5819caa1ca175b85b196"
         "18dfa8b5d7b5f90da7a52b53af08b859a18c986f7aa10fe3f4103b0b5572640a"},
        {112, "15ea848b7af7dd101d06e6676cc3805bd62dd96f6d3cb3ca567cd929f6103f57",
         "b03026ad98cebf4a7506313de01f0c9cb84e44e976e8d5e17c1c5502e65e32d0"
         "b3c4d0a7835853af5d90c1c697c1e8a19bac44ef821469a8996ab79935163002"},
        {127, "c6ecca3765b526ead4149bd7e4ad1db97900b498bde745225113ff59d89c8b29",
         "cc18579bce1b482f693ce6952045fb8c27168665bdb204af8ee7deedb6ef0857"
         "86f33fb6ce44d595dd0826ef2279dc075c80836eb517b537db5838ba3b146d0d"},
        {128, "9527a167197115c5873b02186ffa5a25594cc9c21bec1406260cfe24c592384c",
         "186123353995dfefe95acd1f70709f1282a66e781a1f1bf3d1f262a26b83a778"
         "2f391837083d230a1396ca083b8d4746e805d83b2562519d650b559290043e0c"},
        {239, "9d700e2c2d6a20ec10be927ddaa9ce6eecd3808e21a86ffc141200d6c2af2c88",
         "b265a9314a53777f6d370b713aa35ab92c2d4db0fe3d5c9a4228dac2623f2cb3"
         "0e047177e83b2f253aabfc84fead757127d9c46df8423b64eaf8d7de0798800b"},
        {300, "0c194cfee14363b00d37eab723a816ee440a2c38afac0ff5ba017db8abb4201f",
         "b82a561ff899ff4607facdc9194f7e8e609c3bfe35d7b16ccb0e3d1e1f8d7297"
         "2a1c7c010beedc5e785464f8f5e8a7200a779a8c386f66eb5224d81a81489500"},
    };
    for (const Row& r : rows) {
        const std::string message = messageOf(r.size);
        const ed25519::Key key = bytes<ed25519::Key>(r.key);
        const ed25519::Signature s = bytes<ed25519::Signature>(r.signature);
        CHECK(ed25519::verify(s, message, key));
        CHECK(!ed25519::verify(s, message + "x", key));
        for (size_t i = 0; i < s.size(); i += 5) {
            ed25519::Signature other = s;
            other[i] ^= uint8_t(1 << (i % 8));
            CHECK(!ed25519::verify(other, message, key));
        }
        ed25519::Key other = key;
        other[size_t(r.size) % other.size()] ^= 1;
        CHECK(!ed25519::verify(s, message, other));
        ed25519::Signature again = s;  // its number with the order added: the same point, not a second signature
        for (int i = 0, carry = 0; i < 32; ++i) {
            carry += again[size_t(32 + i)] + int(ed25519::math::kOrder[i]);
            again[size_t(32 + i)] = uint8_t(carry), carry >>= 8;
        }
        CHECK(!ed25519::verify(again, message, key));
    }
}

// 3.0.29-beta.47 (the audit's task 10): the last section "[sign]" of an update.ini signs every byte before it
TEST(update_ini_is_ours_by_its_signature) {
    const std::vector<ed25519::Key>& keys = update::ourKeys();
    const std::string text = "[release]\r\nformat = 2\r\nversion = 9.9.9\r\n";
    const std::string whole = fixture::signedIni(text);
    CHECK(update::signedBy(whole, keys));
    CHECK(!update::signedBy(text, keys));  // none
    CHECK(!update::signedBy("", keys));
    std::string other = whole;
    other[other.find("9.9.9")] = '8';  // another version
    CHECK(!update::signedBy(other, keys));
    CHECK(!update::signedBy(whole + "[package]\r\nref = 1\r\n", keys));  // a line after it, which the parser would read
    CHECK(!update::signedBy(whole + "; words\r\n", keys));
    CHECK(!update::signedBy(whole.substr(0, whole.size() - 3), keys));  // cut
    CHECK(!update::signedBy("; " + whole, keys));
    CHECK(!update::signedBy(fixture::signedIni(text + "x"), keys));  // the section's name inside a line
    std::array<uint8_t, 32> seed{};
    seed[0] = 47;
    const fixture::Signer stranger(seed);
    CHECK(!update::signedBy(fixture::signedIni(text, stranger), keys));
    CHECK(update::signedBy(fixture::signedIni(text, stranger), {keys[0], stranger.key}));  // any of the keys
}

// The two private keys outside the repository are those of core/update_keys: a line signed with each by the OpenSSL
// that tools/release_ini.py asks
TEST(update_keys_are_the_ones_that_sign) {
    const std::string text = "uaRO Graphics: a line to try the keys on\r\n[sign]\r\nsig = ";
    const std::string first = text +
                              "a6ae5bb8fbdda64732e5d60f79afa22752e9a17afcb77d87a25043ff7ec1b968"
                              "19a54a393de63a407a01899a722f43210907ed11d4b1ec2ab17dc4500f9c7c0e";
    const std::string spare = text +
                              "330ba32aeb46aac49bbb2e972df53c52b1ba7b5304a36debe77d20cdba00ed8d"
                              "60956b3b02cc7c0b6039286369d7c7167fea74fb5272573fced2a4c62b07240c";
    CHECK(update::signedBy(first, {update::kUpdateKey}));
    CHECK(update::signedBy(spare, {update::kSpareKey}));
    CHECK(!update::signedBy(first, {update::kSpareKey}));
}
