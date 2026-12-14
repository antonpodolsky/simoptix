// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/games/lmu/lmu_telemetry.h"

#include <windows.h>

#include <cmath>
#include <cstring>
#include <optional>

#include "shared/telemetry/game_adapter.h"
#include "shared/telemetry/games/lmu/lmu_convert.h"
#include "shared/telemetry/games/lmu/lmu_full_telemetry.h"
#include "shared/telemetry/qpc_clock.h"
#include "shared/unique_handle.h"
#include "SharedMemoryInterface.hpp"  // from LMU's Support\SharedMemoryInterface (see build.bat)

namespace {

    constexpr int kQuitAfterQuietWaits = 25;  // 200 ms waits with no update: 5 s means the game has quit

    // LMU's driving session as a key (game_adapter.h): its session type and track, FNV-1a.
    uint64_t SessionKey(long sessionType, const char* track) {
        uint64_t h = 14695981039346656037ull;
        auto mix = [&h](unsigned char c) { h = (h ^ c) * 1099511628211ull; };
        for (size_t i = 0; i < sizeof(sessionType); i++) {
            mix(static_cast<unsigned char>(sessionType >> (8 * i)));
        }
        for (const char* c = track; *c; c++) {
            mix(static_cast<unsigned char>(*c));
        }
        return h;
    }

    // The player's entry in LMU's scoring, or null if the player isn't in it.
    const VehicleScoringInfoV01* PlayerScoring(const SharedMemoryLayout* layout) {
        const ScoringInfoV01& scoring = layout->data.scoring.scoringInfo;

        for (long i = 0; i < scoring.mNumVehicles && i < 104; i++) {
            const VehicleScoringInfoV01& vehicle = layout->data.scoring.vehScoringInfo[i];

            if (vehicle.mIsPlayer) {
                return &vehicle;
            }
        }

        return nullptr;
    }

    // Copies LMU's text `from`, which may fill its array with no end, into `to` (room for `size`).
    template <size_t N>
    void CopyName(char* to, size_t size, const char (&from)[N]) {
        const size_t length = strnlen(from, N);
        const size_t kept = length < size ? length : size - 1;
        memcpy(to, from, kept);
        to[kept] = 0;
    }

    // Copies the session state under LMU's lock (all but connected, t and session), read at `now`
    // (performance-counter seconds).
    void CopySession(const SharedMemoryLayout* layout, double now, SessionState* r) {
        const SharedMemoryTelemetryData& tel = layout->data.telemetry;
        const ScoringInfoV01& scoring = layout->data.scoring.scoringInfo;
        r->kind = SessionKindFromLmu(scoring.mSession);
        r->phase = SessionPhaseFromLmu(scoring.mGamePhase);
        r->driving = scoring.mInRealtime;
        int finishStatus = -1;
        r->inPits = false;

        if (const VehicleScoringInfoV01* player = PlayerScoring(layout)) {
            finishStatus = player->mFinishStatus;
            r->inPits = player->mInPits || player->mInGarageStall;
        }

        r->result = PlayerResultFromLmu(finishStatus);
        const int idx = tel.playerVehicleIdx;
        r->hasCar = tel.playerHasVehicle && idx >= 0 && idx < 104;
        r->speed = 0;
        r->lap = -1;
        r->lapStart = 0;
        r->car[0] = 0;

        if (r->hasCar) {
            const TelemInfoV01& car = tel.telemInfo[idx];
            const TelemVect3& v = car.mLocalVel;
            r->speed = float(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z));
            r->lap = static_cast<int>(car.mLapNumber);

            // The lap's start on the game's session clock, put on the performance counter by how long ago
            // it was at the physics step read now.
            r->lapStart = now - (car.mElapsedTime - car.mLapStartET);
            CopyName(r->car, sizeof(r->car), car.mVehicleModel);
        }

        CopyName(r->track, sizeof(r->track), scoring.mTrackName);
    }

    class Lmu : public GameAdapter {
    public:
        const char* Name() const override { return "Le Mans Ultimate"; }
        bool Open() override;
        GameRead Read(int timeoutMs, GameUpdate* out) override;
        void SetFullTelemetry(bool on) override;
        void Close() override;

    private:
        // Copies the player car's sample under LMU's lock, read at `now` (performance-counter seconds).
        // Returns false for no car.
        bool Copy(double now, CarSample* s, double* elapsed, long* sessionType, char* track);
        // Copies all of the player car's telemetry and scoring for the full telemetry, under LMU's lock,
        // after Copy found the car.
        void CopyFull();

        // Reader thread only (game_adapter.h). While connected: LMU's mapping, update signal and lock.
        UniqueHandle map_;
        MappedView<const SharedMemoryLayout> layout_;
        std::optional<SharedMemoryUpdateWaiter> waiter_;
        std::optional<SharedMemoryLock> lock_;
        double lastElapsed_ = -1;  // the last physics step handed over (LMU's session seconds)
        int quiet_ = 0;            // waits in a row with no update
        // The full telemetry, while a user wants it (SetFullTelemetry), and the copy that each update
        // makes for it.
        LmuFullTelemetry full_;
        bool fullFailed_ = false;  // its file couldn't be written: not tried again until no user wants it
        TelemInfoV01 fullCar_ = {};
        VehicleScoringInfoV01 fullScoring_ = {};
        bool fullHasScoring_ = false;
    };

    bool Lmu::Open() {
        // The game creates the mapping and its events while it runs.
        map_.Reset(OpenFileMappingA(FILE_MAP_READ, FALSE, "LMU_Data"));
        if (map_) {
            waiter_ = SharedMemoryUpdateWaiter::MakeSharedMemoryUpdateWaiter();
        }
        if (waiter_) {
            layout_.Reset(
                static_cast<const SharedMemoryLayout*>(
                    MapViewOfFile(map_.Get(), FILE_MAP_READ, 0, 0, sizeof(SharedMemoryLayout))
                )
            );
        }

        if (layout_) {
            lock_ = SharedMemoryLock::MakeSharedMemoryLock();
        }
        if (!lock_) {
            Close();
            return false;
        }

        lastElapsed_ = -1;
        quiet_ = 0;
        return true;
    }

    void Lmu::SetFullTelemetry(bool on) {
        if (!on) {
            full_.Stop();
            fullFailed_ = false;
            return;
        }

        if (!full_.IsOpen() && !fullFailed_) {
            fullFailed_ = !full_.Start();
        }
    }

    void Lmu::Close() {
        full_.Stop();
        fullFailed_ = false;
        lock_.reset();
        waiter_.reset();
        layout_.Reset();
        map_.Reset();
    }

    bool Lmu::Copy(double now, CarSample* s, double* elapsed, long* sessionType, char* track) {
        const SharedMemoryTelemetryData& tel = layout_->data.telemetry;
        const int idx = tel.playerVehicleIdx;
        if (!tel.playerHasVehicle || idx < 0 || idx >= 104) {
            return false;
        }
        const TelemInfoV01& v = tel.telemInfo[idx];
        *elapsed = v.mElapsedTime;
        s->accel = CarVectorFromLmu(v.mLocalAccel.x, v.mLocalAccel.y, v.mLocalAccel.z);
        s->velocity = CarVectorFromLmu(v.mLocalVel.x, v.mLocalVel.y, v.mLocalVel.z);
        s->throttle = float(v.mUnfilteredThrottle);
        s->brake = float(v.mUnfilteredBrake);
        s->steering = static_cast<float>(v.mUnfilteredSteering);
        s->tcActive = v.mTCActive;
        s->absActive = v.mABSActive;

        for (int w = 0; w < kWheels; w++) {
            const TelemWheelV01& wheel = v.mWheel[w];
            s->wheels[w] = CarWheelFromLmu(
                wheel.mLongitudinalGroundVel,
                wheel.mLateralGroundVel,
                wheel.mSurfaceType
            );
        }

        // The lap's number and start come with each physics step. Its distance comes from the scoring,
        // which LMU updates 5 times a second: each new value is the distance at the step that brings it
        // (findings\telemetry.md, "The lap distance").
        s->position = WorldVectorFromLmu(v.mPos.x, v.mPos.y, v.mPos.z);
        s->lap = static_cast<int>(v.mLapNumber);
        s->lapStart = now - (v.mElapsedTime - v.mLapStartET);
        const VehicleScoringInfoV01* player = PlayerScoring(layout_.Get());
        s->lapDistance = player ? static_cast<float>(player->mLapDist) : 0;

        const ScoringInfoV01& scoring = layout_->data.scoring.scoringInfo;
        s->trackLength = static_cast<float>(scoring.mLapDist);
        *sessionType = scoring.mSession;
        memcpy(track, scoring.mTrackName, 64);
        track[63] = 0;
        return true;
    }

    void Lmu::CopyFull() {
        const SharedMemoryTelemetryData& tel = layout_->data.telemetry;
        fullCar_ = tel.telemInfo[tel.playerVehicleIdx];

        const VehicleScoringInfoV01* player = PlayerScoring(layout_.Get());
        fullHasScoring_ = player != nullptr;

        if (player) {
            fullScoring_ = *player;
        }
    }

    GameRead Lmu::Read(int timeoutMs, GameUpdate* out) {
        if (!waiter_->WaitForNextFrame(timeoutMs)) {
            return ++quiet_ <= kQuitAfterQuietWaits ? GameRead::Nothing : GameRead::Gone;
        }

        quiet_ = 0;

        // Never make the game wait for us: if it holds the lock, skip this update.
        if (!lock_->TryLockSpin(2000)) {
            return GameRead::Nothing;
        }

        const double now = QpcNow();
        double elapsed = -1;
        long sessionType = 0;
        char track[64];
        const bool has = Copy(now, &out->car, &elapsed, &sessionType, track);
        const bool full = has && full_.IsOpen();

        if (full) {
            CopyFull();
        }

        CopySession(layout_.Get(), now, &out->session);
        lock_->Unlock();

        if (full) {
            full_.Add(now, fullCar_, fullHasScoring_ ? &fullScoring_ : nullptr);
        }

        out->hasCar = has && elapsed != lastElapsed_;  // a car, and a new physics step
        if (out->hasCar) {
            lastElapsed_ = elapsed;
            out->sessionKey = SessionKey(sessionType, track);
            out->sessionClock = elapsed;
        }

        out->session.t = out->car.t = now;
        return GameRead::Update;
    }

}

GameAdapter* LmuAdapter() {
    // Never destroyed, like the telemetry reader that uses it: the reader's thread may still run while the
    // DLL unloads.
    static Lmu* lmu = new Lmu();
    return lmu;
}
