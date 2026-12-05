// SPDX-License-Identifier: MIT
// Copyright (c) 2026 waya0125
#pragma once

#ifdef _WIN32

#include "IBonDriver2.h"
#include "AsieStreamCipher.hpp"
#include "bondriver_common/B25Decoder.hpp"
#include "Mtvu3sDevice.hpp"
#include "SatChannelTable.hpp"
#include "bondriver_common/Settler.hpp"
#include "UsbSelect.hpp"
#include "Ut100bDevice.hpp"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace friio {

enum class Model { Auto, Ut100b, Mtvu3s };

struct Config {
    Model model = Model::Auto;
    int device_index = kAutoDeviceIndex; // -1 = 空きデバイス自動選択
    bool enable_b25 = true;
    bool no_settle = false;
    std::wstring firmware_path;
    uint16_t firmware_index = 0x5399;
};

class BonDriverFriio : public IBonDriver2 {
public:
    explicit BonDriverFriio(HMODULE module);
    ~BonDriverFriio();

    const BOOL OpenTuner(void) override;
    void CloseTuner(void) override;

    const BOOL SetChannel(const BYTE bCh) override;
    const float GetSignalLevel(void) override;

    const DWORD WaitTsStream(const DWORD dwTimeOut = 0) override;
    const DWORD GetReadyCount(void) override;

    const BOOL GetTsStream(BYTE* pDst, DWORD* pdwSize, DWORD* pdwRemain) override;
    const BOOL GetTsStream(BYTE** ppDst, DWORD* pdwSize, DWORD* pdwRemain) override;

    void PurgeTsStream(void) override;

    LPCTSTR GetTunerName(void) override;
    const BOOL IsTunerOpening(void) override;

    LPCTSTR EnumTuningSpace(const DWORD dwSpace) override;
    LPCTSTR EnumChannelName(const DWORD dwSpace, const DWORD dwChannel) override;

    const BOOL SetChannel(const DWORD dwSpace, const DWORD dwChannel) override;

    const DWORD GetCurSpace(void) override;
    const DWORD GetCurChannel(void) override;

    void Release(void) override;

private:
    void LoadIni(HMODULE module);
    void OnRawChunk(const uint8_t* data, size_t len);
    std::vector<uint8_t> AlignAndDecrypt(const uint8_t* data, size_t len);
    void StartDecodeWorker();
    void StopDecodeWorker();
    void ResetDecodePipeline();
    void PushOutput(std::vector<uint8_t>&& packets);

    Config cfg_;
    Model active_model_ = Model::Auto;
    Ut100bDevice ut100b_;
    Mtvu3sDevice u3s_;
    bool is_open_ = false;

    DWORD cur_space_ = 0;
    DWORD cur_channel_ = 0;
    std::wstring tuner_name_ = L"BonDriver_Friio";
    std::wstring space_name_buf_;
    std::wstring channel_name_buf_;
    SatChannelTable sat_table_ = SatChannelTable::Default();

    // ストリーム処理（ストリームスレッド専用）
    size_t stale_drop_ = 0;
    std::vector<uint8_t> rest_;
    bondriver_common::Settler settler_{5000, 200000};
    bondriver_common::B25Decoder b25_;
    bool b25_active_ = false;

    // B25 復号ワーカースレッド（USB 受信スレッドを ECM 待機でブロックしないため分離）
    static constexpr size_t kMaxRawQueueChunks = 2048;
    std::mutex raw_mu_;
    std::condition_variable raw_cv_;
    std::condition_variable decode_idle_cv_;
    std::deque<std::vector<uint8_t>> raw_queue_;
    bool decode_stop_ = false;
    bool decode_busy_ = false;
    std::thread decode_thread_;

    // 出力キュー
    static constexpr size_t kMaxQueueChunks = 2048;
    std::mutex queue_mu_;
    std::condition_variable queue_cv_;
    std::deque<std::vector<uint8_t>> queue_;
    std::vector<uint8_t> last_out_;
};

} // namespace friio

#endif // _WIN32
