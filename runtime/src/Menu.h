// SPDX-License-Identifier: MIT
// The page of GravityAPI in LeviLauncher's Mod Menu, its settings file and the worker thread.
#pragma once
#include <atomic>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

namespace gravityapi::runtime {
class Menu {
public:
    void open(std::string owner, const std::filesystem::path &configFile, const std::filesystem::path &statusFile);
    bool show();
    void hide();
    void close();
    [[nodiscard]] std::string schema(); // the page as JSON (also used by the tests)
    void changed(const std::string &key, const std::string &value);

private:
    void load();
    void store();
    void work();
    std::string mOwner, mSent;
    std::filesystem::path mConfig, mStatus;
    std::mutex mLock;
    std::thread mWorker;
    std::atomic<bool> mRun{}, mShown{};
    bool mDirty{}, mTurn{}; // mTurn makes the page differ after every touch, so the launcher shows the real values again
    double mTouched{}, mWrote{};
};
} // namespace gravityapi::runtime
