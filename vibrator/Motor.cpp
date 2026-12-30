/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The motor of the Lumia 1520 turns with the voltage of the PM8941 vibration
 * output, from 1.2 to 3.1 V, and nothing can brake it. Measured by the sound it
 * makes: 226 turns a second at 3.1 V, 176 at 2.1 V, the voltage of the stock
 * configuration, and none at all for a pulse under 18 ms. So it starts with 3.1 V,
 * whatever it is asked, and goes on with the voltage of the strength it has to keep.
 */

#include "Motor.h"

#include <android-base/logging.h>
#include <android-base/unique_fd.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace aidl {
namespace android {
namespace hardware {
namespace vibrator {

namespace {

constexpr char kEnable[] = "/sys/class/timed_output/vibrator/enable";
constexpr char kLevel[] = "/sys/class/timed_output/vibrator/vtg_level";

/* In tenths of a volt */
constexpr int kStartLevel = 31;
constexpr int kFullLevel = 21;
constexpr int kLowLevel = 12;
/* How long the start takes to reach the speed of kFullLevel and of kLowLevel */
constexpr float kStartFullMs = 50;
constexpr float kStartLowMs = 22;

bool write(::android::base::unique_fd* fd, const char* path, int value) {
    if (!fd->ok()) fd->reset(open(path, O_WRONLY | O_CLOEXEC));
    const std::string text = std::to_string(value);
    if (fd->ok() && pwrite(fd->get(), text.data(), text.size(), 0) == ssize_t(text.size()))
        return true;
    PLOG(ERROR) << "Can't write " << value << " to " << path;
    fd->reset();
    return false;
}

class PmicMotor : public Motor {
  public:
    PmicMotor()
        : Motor({
                  .pulseMs = {{0.00f, 0}, {0.06f, 17}, {0.12f, 20}, {0.21f, 22}, {0.31f, 24},
                              {0.45f, 27}, {0.60f, 33}, {0.80f, 41}, {1.00f, 50}},
                  .magnitude = {{0.36f, 0.0f}, {0.57f, 0.33f}, {0.80f, 0.67f}, {1.00f, 1.0f}},
                  .brakeMs = 35,
                  .shortMs = 50,
                  .leadMs = 14,
          }),
          mThread(&PmicMotor::loop, this) {}

    bool play(uint16_t magnitude, int32_t ms, bool start) override {
        std::lock_guard<std::mutex> lock(mLock);
        const auto now = Clock::now();
        /* The kernel stops the motor by itself at mEnd */
        if (now >= mEnd) mTurning = false;
        if (start) mStart = now;
        mEnd = mStart + std::chrono::milliseconds(ms);
        if (!magnitude || now >= mEnd) return stopLocked();

        const float share = magnitude / float(UINT16_MAX);
        mSteadyLevel = kLowLevel + std::lround((kFullLevel - kLowLevel) * share);
        if (!mTurning) mTurningSince = now;
        mTurning = true;
        mSteadyAt = mTurningSince + std::chrono::milliseconds(std::lround(
                                            kStartLowMs + (kStartFullMs - kStartLowMs) * share));
        const bool starting = now < mSteadyAt;
        if (!starting) mSteadyAt = Clock::time_point::max();
        mChanged.notify_one();
        return driveLocked(starting ? kStartLevel : mSteadyLevel, now);
    }

    bool stop() override {
        std::lock_guard<std::mutex> lock(mLock);
        return stopLocked();
    }

  private:
    using Clock = std::chrono::steady_clock;

    /* The driver takes the voltage when it is enabled, even if it already was */
    bool driveLocked(int level, Clock::time_point now) {
        const int left = std::chrono::ceil<std::chrono::milliseconds>(mEnd - now).count();
        /* Without the voltage it still vibrates, at the last one */
        write(&mLevelFd, kLevel, level);
        return write(&mEnableFd, kEnable, left);
    }

    bool stopLocked() {
        mTurning = false;
        mEnd = Clock::now();
        mSteadyAt = Clock::time_point::max();
        return write(&mEnableFd, kEnable, 0);
    }

    /* From the start to the steady voltage */
    void loop() {
        std::unique_lock<std::mutex> lock(mLock);
        for (;;) {
            if (mSteadyAt == Clock::time_point::max()) {
                mChanged.wait(lock);
                continue;
            }
            const auto now = Clock::now();
            if (now < mSteadyAt) {
                mChanged.wait_until(lock, mSteadyAt);
                continue;
            }
            mSteadyAt = Clock::time_point::max();
            if (mTurning && now < mEnd) driveLocked(mSteadyLevel, now);
        }
    }

    std::mutex mLock;
    std::condition_variable mChanged;
    ::android::base::unique_fd mEnableFd;
    ::android::base::unique_fd mLevelFd;
    int mSteadyLevel = kFullLevel;
    bool mTurning = false;
    Clock::time_point mTurningSince;
    Clock::time_point mStart;
    Clock::time_point mEnd;
    Clock::time_point mSteadyAt = Clock::time_point::max();
    std::thread mThread;
};

}  // namespace

std::unique_ptr<Motor> makeMotor() {
    return std::make_unique<PmicMotor>();
}

}  // namespace vibrator
}  // namespace hardware
}  // namespace android
}  // namespace aidl
