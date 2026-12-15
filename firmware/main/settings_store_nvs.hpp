#pragma once

#include "app/settings_store.hpp"

namespace fw {

class NvsSettingsStore final : public app::ISettingsStore {
public:
    NvsSettingsStore() = default;
    ~NvsSettingsStore() override = default;

    [[nodiscard]] app::PersistedSettings load() const override;
    bool save(const app::PersistedSettings& settings) const override;
};

} // namespace fw
