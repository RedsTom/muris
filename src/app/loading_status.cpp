#include "loading_status.hpp"

#include "i18n.hpp"

#include <algorithm>
#include <cstdio>

namespace app {

LoadingStatus compute_loading_status(
    ha::HaConnState conn_state,
    const ha::IHaClient::HaLoadProgress& prog
) {
    char buf[96];
    if (conn_state == ha::HaConnState::Connecting) {
        return {10, i18n::kLoadingStageConnect};
    }
    if (conn_state == ha::HaConnState::Authenticating) {
        return {25, i18n::kLoadingStageAuth};
    }
    const bool has_rx = (prog.rx_total_bytes > 4096 && prog.rx_bytes > 0);
    const int rx_kb = prog.rx_bytes / 1024;
    const int tot_kb = std::max(1, prog.rx_total_bytes / 1024);

    if (prog.active && prog.total > 0) {
        const int pct = 72 + (28 * prog.loaded) / prog.total;
        std::snprintf(buf, sizeof(buf), i18n::kLoadingDevicesProgressFmt, prog.loaded, prog.total);
        return {std::min(pct, 99), buf};
    }
    if (prog.registries_done < 3) {
        int pct = 35 + prog.registries_done * 8;
        if (has_rx) {
            pct += (8 * std::min(prog.rx_bytes, prog.rx_total_bytes)) / prog.rx_total_bytes;
            std::snprintf(buf, sizeof(buf), i18n::kLoadingStageRegsKbFmt, prog.registries_done, rx_kb, tot_kb);
        } else {
            std::snprintf(buf, sizeof(buf), i18n::kLoadingStageRegsFmt, prog.registries_done);
        }
        return {std::min(pct, 59), buf};
    }
    if (!prog.states_received) {
        int pct = 59;
        if (has_rx) {
            pct += (13 * std::min(prog.rx_bytes, prog.rx_total_bytes)) / prog.rx_total_bytes;
            std::snprintf(buf, sizeof(buf), i18n::kLoadingStageStatesKbFmt, rx_kb, tot_kb);
        } else {
            std::snprintf(buf, sizeof(buf), "%s", i18n::kLoadingStageStates);
        }
        return {std::min(pct, 72), buf};
    }
    return {100, i18n::kConnectedHome};
}

} // namespace app
