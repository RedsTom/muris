#include "settings_store_nvs.hpp"

#include <cstring>
#include <mutex>
#include <string>
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "nvs.h"
#include "psa/crypto.h"

namespace fw {

namespace {
constexpr const char* kTag = "settings_nvs";
constexpr const char* kNamespace = "muris";
constexpr const char* kKey = "settings_json";
constexpr unsigned char kMagic[5] = {'M', 'E', 'N', 'C', '1'};
constexpr size_t kNonceLen = 12;
constexpr size_t kTagLen = 16;
constexpr size_t kHeaderLen = sizeof(kMagic) + kNonceLen;
constexpr size_t kKeyLen = 32;

void ensure_crypto() {
    static std::once_flag once;
    std::call_once(once, []() {
        const psa_status_t st = psa_crypto_init();
        if (st != PSA_SUCCESS) {
            ESP_LOGE(kTag, "psa_crypto_init failed: %d", static_cast<int>(st));
        }
    });
}

void derive_key(unsigned char key[kKeyLen]) {
    ensure_crypto();
    unsigned char mac[6] = {};
    esp_efuse_mac_get_default(mac);
    const char salt[] = "muris-nvs-settings-v1";
    unsigned char input[sizeof(salt) - 1 + sizeof(mac)];
    std::memcpy(input, salt, sizeof(salt) - 1);
    std::memcpy(input + sizeof(salt) - 1, mac, sizeof(mac));
    size_t out_len = 0;
    psa_hash_compute(PSA_ALG_SHA_256, input, sizeof(input), key, kKeyLen, &out_len);
}

bool encrypt_json(const std::string& plain, std::string& out) {
    ensure_crypto();
    unsigned char key[kKeyLen];
    derive_key(key);
    unsigned char nonce[kNonceLen];
    esp_fill_random(nonce, sizeof(nonce));

    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attr, 256);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
    psa_set_key_algorithm(&attr, PSA_ALG_GCM);
    psa_key_id_t key_id = 0;
    psa_status_t st = psa_import_key(&attr, key, sizeof(key), &key_id);
    if (st != PSA_SUCCESS) return false;

    std::string cipher(plain.size() + kTagLen, '\0');
    size_t cipher_len = 0;
    st = psa_aead_encrypt(key_id, PSA_ALG_GCM,
                          nonce, sizeof(nonce), nullptr, 0,
                          reinterpret_cast<const uint8_t*>(plain.data()), plain.size(),
                          reinterpret_cast<uint8_t*>(cipher.data()), cipher.size(), &cipher_len);
    psa_destroy_key(key_id);
    if (st != PSA_SUCCESS) return false;
    cipher.resize(cipher_len);
    out.assign(reinterpret_cast<const char*>(kMagic), sizeof(kMagic));
    out.append(reinterpret_cast<const char*>(nonce), sizeof(nonce));
    out.append(cipher);
    return true;
}

bool decrypt_json(const std::string& raw, std::string& plain) {
    ensure_crypto();
    if (raw.size() <= kHeaderLen + kTagLen) return false;
    if (std::memcmp(raw.data(), kMagic, sizeof(kMagic)) != 0) return false;
    const unsigned char* nonce = reinterpret_cast<const unsigned char*>(raw.data() + sizeof(kMagic));
    const unsigned char* cipher = nonce + kNonceLen;
    const size_t cipher_len = raw.size() - kHeaderLen;

    unsigned char key[kKeyLen];
    derive_key(key);
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attr, 256);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
    psa_set_key_algorithm(&attr, PSA_ALG_GCM);
    psa_key_id_t key_id = 0;
    psa_status_t st = psa_import_key(&attr, key, sizeof(key), &key_id);
    if (st != PSA_SUCCESS) return false;

    plain.assign(cipher_len - kTagLen, '\0');
    size_t plain_len = 0;
    st = psa_aead_decrypt(key_id, PSA_ALG_GCM,
                          nonce, kNonceLen, nullptr, 0,
                          cipher, cipher_len,
                          reinterpret_cast<uint8_t*>(plain.data()), plain.size(), &plain_len);
    psa_destroy_key(key_id);
    if (st != PSA_SUCCESS) return false;
    plain.resize(plain_len);
    return true;
}

} // namespace

app::PersistedSettings NvsSettingsStore::load() const {
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNamespace, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        if (err != ESP_ERR_NVS_NOT_FOUND) {
            ESP_LOGW(kTag, "nvs_open(RO) failed: %s", esp_err_to_name(err));
        }
        return {};
    }

    size_t required_size = 0;
    err = nvs_get_blob(handle, kKey, nullptr, &required_size);
    if (err != ESP_OK || required_size == 0) {
        nvs_close(handle);
        return {};
    }

    std::string raw(required_size, '\0');
    err = nvs_get_blob(handle, kKey, raw.data(), &required_size);
    nvs_close(handle);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "nvs_get_blob failed: %s", esp_err_to_name(err));
        return {};
    }
    raw.resize(required_size);

    std::string json;
    if (!raw.empty() && raw[0] == '{') {
        json = raw; // legacy plaintext settings
    } else if (!decrypt_json(raw, json)) {
        ESP_LOGW(kTag, "Settings decryption failed");
        return {};
    }

    return app::deserialize_settings_json(json);
}

bool NvsSettingsStore::save(const app::PersistedSettings& settings) const {
    const std::string json = app::serialize_settings_json(settings);
    std::string blob;
    if (!encrypt_json(json, blob)) {
        ESP_LOGE(kTag, "Settings encryption failed");
        return false;
    }

    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "nvs_open(RW) failed: %s", esp_err_to_name(err));
        return false;
    }

    err = nvs_set_blob(handle, kKey, blob.data(), blob.size());
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);

    if (err != ESP_OK) {
        ESP_LOGE(kTag, "NVS save failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

} // namespace fw
