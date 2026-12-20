// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/games/lmu/lmu_full_telemetry_columns.h"

#include <algorithm>
#include <charconv>
#include <cstdint>  // before LMU's headers, which use uint8_t without including it
#include <cstdio>
#include <type_traits>

#include "InternalsPlugin.hpp"  // in LMU's Support\SharedMemoryInterface, which src\shared\telemetry\CMakeLists.txt finds

namespace {

    // LMU's fields, in the order of its structs. A visitor gets Field(name, value) for each field that is
    // a column, Reserved(value) for the bytes LMU keeps free, and Enter and Leave around the fields of one
    // wheel.

    template <class Visitor>
    void VisitWheel(const TelemWheelV01& w, Visitor& v) {
        v.Field("mSuspensionDeflection", w.mSuspensionDeflection);
        v.Field("mRideHeight", w.mRideHeight);
        v.Field("mSuspForce", w.mSuspForce);
        v.Field("mBrakeTemp", w.mBrakeTemp);
        v.Field("mBrakePressure", w.mBrakePressure);
        v.Field("mRotation", w.mRotation);
        v.Field("mLateralPatchVel", w.mLateralPatchVel);
        v.Field("mLongitudinalPatchVel", w.mLongitudinalPatchVel);
        v.Field("mLateralGroundVel", w.mLateralGroundVel);
        v.Field("mLongitudinalGroundVel", w.mLongitudinalGroundVel);
        v.Field("mCamber", w.mCamber);
        v.Field("mLateralForce", w.mLateralForce);
        v.Field("mLongitudinalForce", w.mLongitudinalForce);
        v.Field("mTireLoad", w.mTireLoad);
        v.Field("mGripFract", w.mGripFract);
        v.Field("mPressure", w.mPressure);
        v.Field("mTemperature", w.mTemperature);
        v.Field("mWear", w.mWear);
        v.Field("mTerrainName", w.mTerrainName);
        v.Field("mSurfaceType", w.mSurfaceType);
        v.Field("mFlat", w.mFlat);
        v.Field("mDetached", w.mDetached);
        v.Field("mStaticUndeflectedRadius", w.mStaticUndeflectedRadius);
        v.Field("mVerticalTireDeflection", w.mVerticalTireDeflection);
        v.Field("mWheelYLocation", w.mWheelYLocation);
        v.Field("mToe", w.mToe);
        v.Field("mTireCarcassTemperature", w.mTireCarcassTemperature);
        v.Field("mTireInnerLayerTemperature", w.mTireInnerLayerTemperature);
        v.Field("mOptimalTemp", w.mOptimalTemp);
        v.Field("mCompoundIndex", w.mCompoundIndex);
        v.Field("mCompoundType", w.mCompoundType);
        v.Reserved(w.mExpansion);
    }

    template <class Visitor>
    void VisitTelemetry(const TelemInfoV01& t, Visitor& v) {
        v.Field("mID", t.mID);
        v.Field("mDeltaTime", t.mDeltaTime);
        v.Field("mElapsedTime", t.mElapsedTime);
        v.Field("mLapNumber", t.mLapNumber);
        v.Field("mLapStartET", t.mLapStartET);
        v.Field("mVehicleName", t.mVehicleName);
        v.Field("mTrackName", t.mTrackName);
        v.Field("mPos", t.mPos);
        v.Field("mLocalVel", t.mLocalVel);
        v.Field("mLocalAccel", t.mLocalAccel);
        v.Field("mOri", t.mOri);
        v.Field("mLocalRot", t.mLocalRot);
        v.Field("mLocalRotAccel", t.mLocalRotAccel);
        v.Field("mGear", t.mGear);
        v.Field("mEngineRPM", t.mEngineRPM);
        v.Field("mEngineWaterTemp", t.mEngineWaterTemp);
        v.Field("mEngineOilTemp", t.mEngineOilTemp);
        v.Field("mClutchRPM", t.mClutchRPM);
        v.Field("mUnfilteredThrottle", t.mUnfilteredThrottle);
        v.Field("mUnfilteredBrake", t.mUnfilteredBrake);
        v.Field("mUnfilteredSteering", t.mUnfilteredSteering);
        v.Field("mUnfilteredClutch", t.mUnfilteredClutch);
        v.Field("mFilteredThrottle", t.mFilteredThrottle);
        v.Field("mFilteredBrake", t.mFilteredBrake);
        v.Field("mFilteredSteering", t.mFilteredSteering);
        v.Field("mFilteredClutch", t.mFilteredClutch);
        v.Field("mSteeringShaftTorque", t.mSteeringShaftTorque);
        v.Field("mFront3rdDeflection", t.mFront3rdDeflection);
        v.Field("mRear3rdDeflection", t.mRear3rdDeflection);
        v.Field("mFrontWingHeight", t.mFrontWingHeight);
        v.Field("mFrontRideHeight", t.mFrontRideHeight);
        v.Field("mRearRideHeight", t.mRearRideHeight);
        v.Field("mDrag", t.mDrag);
        v.Field("mFrontDownforce", t.mFrontDownforce);
        v.Field("mRearDownforce", t.mRearDownforce);
        v.Field("mFuel", t.mFuel);
        v.Field("mEngineMaxRPM", t.mEngineMaxRPM);
        v.Field("mScheduledStops", t.mScheduledStops);
        v.Field("mOverheating", t.mOverheating);
        v.Field("mDetached", t.mDetached);
        v.Field("mHeadlights", t.mHeadlights);
        v.Field("mDentSeverity", t.mDentSeverity);
        v.Field("mLastImpactET", t.mLastImpactET);
        v.Field("mLastImpactMagnitude", t.mLastImpactMagnitude);
        v.Field("mLastImpactPos", t.mLastImpactPos);
        v.Field("mEngineTorque", t.mEngineTorque);
        v.Field("mCurrentSector", t.mCurrentSector);
        v.Field("mSpeedLimiter", t.mSpeedLimiter);
        v.Field("mMaxGears", t.mMaxGears);
        v.Field("mFrontTireCompoundIndex", t.mFrontTireCompoundIndex);
        v.Field("mRearTireCompoundIndex", t.mRearTireCompoundIndex);
        v.Field("mFuelCapacity", t.mFuelCapacity);
        v.Field("mFrontFlapActivated", t.mFrontFlapActivated);
        v.Field("mRearFlapActivated", t.mRearFlapActivated);
        v.Field("mRearFlapLegalStatus", t.mRearFlapLegalStatus);
        v.Field("mIgnitionStarter", t.mIgnitionStarter);
        v.Field("mFrontTireCompoundName", t.mFrontTireCompoundName);
        v.Field("mRearTireCompoundName", t.mRearTireCompoundName);
        v.Field("mSpeedLimiterAvailable", t.mSpeedLimiterAvailable);
        v.Field("mAntiStallActivated", t.mAntiStallActivated);
        v.Reserved(t.mUnused);
        v.Field("mVisualSteeringWheelRange", t.mVisualSteeringWheelRange);
        v.Field("mRearBrakeBias", t.mRearBrakeBias);
        v.Field("mTurboBoostPressure", t.mTurboBoostPressure);
        v.Field("mPhysicsToGraphicsOffset", t.mPhysicsToGraphicsOffset);
        v.Field("mPhysicalSteeringWheelRange", t.mPhysicalSteeringWheelRange);
        v.Field("mDeltaBest", t.mDeltaBest);
        v.Field("mBatteryChargeFraction", t.mBatteryChargeFraction);
        v.Field("mElectricBoostMotorTorque", t.mElectricBoostMotorTorque);
        v.Field("mElectricBoostMotorRPM", t.mElectricBoostMotorRPM);
        v.Field("mElectricBoostMotorTemperature", t.mElectricBoostMotorTemperature);
        v.Field("mElectricBoostWaterTemperature", t.mElectricBoostWaterTemperature);
        v.Field("mElectricBoostMotorState", t.mElectricBoostMotorState);
        v.Field("mLapInvalidated", t.mLapInvalidated);
        v.Field("mABSActive", t.mABSActive);
        v.Field("mTCActive", t.mTCActive);
        v.Field("mSpeedLimiterActive", t.mSpeedLimiterActive);
        v.Field("mWiperState", t.mWiperState);
        v.Field("mTC", t.mTC);
        v.Field("mTCMax", t.mTCMax);
        v.Field("mTCSlip", t.mTCSlip);
        v.Field("mTCSlipMax", t.mTCSlipMax);
        v.Field("mTCCut", t.mTCCut);
        v.Field("mTCCutMax", t.mTCCutMax);
        v.Field("mABS", t.mABS);
        v.Field("mABSMax", t.mABSMax);
        v.Field("mMotorMap", t.mMotorMap);
        v.Field("mMotorMapMax", t.mMotorMapMax);
        v.Field("mMigration", t.mMigration);
        v.Field("mMigrationMax", t.mMigrationMax);
        v.Field("mFrontAntiSway", t.mFrontAntiSway);
        v.Field("mFrontAntiSwayMax", t.mFrontAntiSwayMax);
        v.Field("mRearAntiSway", t.mRearAntiSway);
        v.Field("mRearAntiSwayMax", t.mRearAntiSwayMax);
        v.Field("mLiftAndCoastProgress", t.mLiftAndCoastProgress);
        v.Field("mTrackLimitsSteps", t.mTrackLimitsSteps);
        v.Field("mRegen", t.mRegen);
        v.Field("mSoC", t.mSoC);
        v.Field("mVirtualEnergy", t.mVirtualEnergy);
        v.Field("mTimeGapCarAhead", t.mTimeGapCarAhead);
        v.Field("mTimeGapCarBehind", t.mTimeGapCarBehind);
        v.Field("mTimeGapPlaceAhead", t.mTimeGapPlaceAhead);
        v.Field("mTimeGapPlaceBehind", t.mTimeGapPlaceBehind);
        v.Field("mVehicleModel", t.mVehicleModel);
        v.Field("mVehicleClass", t.mVehicleClass);
        v.Field("mVehicleChampionship", t.mVehicleChampionship);
        v.Reserved(t.mExpansion);

        for (int i = 0; i < 4; i++) {
            v.Enter("mWheel", i);
            VisitWheel(t.mWheel[i], v);
            v.Leave();
        }
    }

    template <class Visitor>
    void VisitScoring(const VehicleScoringInfoV01& s, Visitor& v) {
        v.Field("mID", s.mID);
        v.Field("mDriverName", s.mDriverName);
        v.Field("mVehicleName", s.mVehicleName);
        v.Field("mTotalLaps", s.mTotalLaps);
        v.Field("mSector", s.mSector);
        v.Field("mFinishStatus", s.mFinishStatus);
        v.Field("mLapDist", s.mLapDist);
        v.Field("mPathLateral", s.mPathLateral);
        v.Field("mTrackEdge", s.mTrackEdge);
        v.Field("mBestSector1", s.mBestSector1);
        v.Field("mBestSector2", s.mBestSector2);
        v.Field("mBestLapTime", s.mBestLapTime);
        v.Field("mLastSector1", s.mLastSector1);
        v.Field("mLastSector2", s.mLastSector2);
        v.Field("mLastLapTime", s.mLastLapTime);
        v.Field("mCurSector1", s.mCurSector1);
        v.Field("mCurSector2", s.mCurSector2);
        v.Field("mNumPitstops", s.mNumPitstops);
        v.Field("mNumPenalties", s.mNumPenalties);
        v.Field("mIsPlayer", s.mIsPlayer);
        v.Field("mControl", s.mControl);
        v.Field("mInPits", s.mInPits);
        v.Field("mPlace", s.mPlace);
        v.Field("mVehicleClass", s.mVehicleClass);
        v.Field("mTimeBehindNext", s.mTimeBehindNext);
        v.Field("mLapsBehindNext", s.mLapsBehindNext);
        v.Field("mTimeBehindLeader", s.mTimeBehindLeader);
        v.Field("mLapsBehindLeader", s.mLapsBehindLeader);
        v.Field("mLapStartET", s.mLapStartET);
        v.Field("mPos", s.mPos);
        v.Field("mLocalVel", s.mLocalVel);
        v.Field("mLocalAccel", s.mLocalAccel);
        v.Field("mOri", s.mOri);
        v.Field("mLocalRot", s.mLocalRot);
        v.Field("mLocalRotAccel", s.mLocalRotAccel);
        v.Field("mHeadlights", s.mHeadlights);
        v.Field("mPitState", s.mPitState);
        v.Field("mServerScored", s.mServerScored);
        v.Field("mIndividualPhase", s.mIndividualPhase);
        v.Field("mQualification", s.mQualification);
        v.Field("mTimeIntoLap", s.mTimeIntoLap);
        v.Field("mEstimatedLapTime", s.mEstimatedLapTime);
        v.Field("mPitGroup", s.mPitGroup);
        v.Field("mFlag", s.mFlag);
        v.Field("mUnderYellow", s.mUnderYellow);
        v.Field("mCountLapFlag", s.mCountLapFlag);
        v.Field("mInGarageStall", s.mInGarageStall);
        v.Field("mUpgradePack", s.mUpgradePack);
        v.Field("mPitLapDist", s.mPitLapDist);
        v.Field("mBestLapSector1", s.mBestLapSector1);
        v.Field("mBestLapSector2", s.mBestLapSector2);
        v.Field("mSteamID", s.mSteamID);
        v.Field("mVehFilename", s.mVehFilename);
        v.Field("mAttackMode", s.mAttackMode);
        v.Field("mFuelFraction", s.mFuelFraction);
        v.Field("mDRSState", s.mDRSState);
        v.Reserved(s.mExpansion);
    }

    // A line of text being written into a buffer of the caller's. Nothing is written past its end: once
    // something doesn't fit, Finish returns 0.
    class Line {
    public:
        Line(char* out, size_t size) : start_(out), at_(out), end_(out + size) {}

        // Starts a column: a comma before each one but the first.
        void Column() {
            if (columns_++ > 0) {
                Put(',');
            }
        }

        void Put(char c) {
            if (at_ == end_) {
                fits_ = false;
                return;
            }

            *at_++ = c;
        }

        void Text(const char* text) {
            for (; *text; text++) {
                Put(*text);
            }
        }

        // A number, exactly and in its shortest form.
        template <class T>
        void Number(T value) {
            const std::to_chars_result r = std::to_chars(at_, end_, value);

            if (r.ec != std::errc()) {
                fits_ = false;
                return;
            }

            at_ = r.ptr;
        }

        // Ends the line with its newline. Returns its length, 0 if it didn't fit.
        size_t Finish() {
            Put('\n');

            return fits_ ? static_cast<size_t>(at_ - start_) : 0;
        }

    private:
        char* const start_;
        char* at_;
        char* const end_;
        int columns_ = 0;
        bool fits_ = true;
    };

    // The name of the column being written: the parts above it (`telemetry.`, `mWheel[2].`) and its own
    // (`mPos`, `.x`).
    class ColumnName {
    public:
        // Adds `part` (and `[index]` when it isn't negative). Returns the length before, for Cut.
        size_t Add(const char* part, int index = -1) {
            const size_t before = length_;
            const int n = index < 0
                              ? snprintf(text_ + length_, sizeof(text_) - length_, "%s", part)
                              : snprintf(text_ + length_, sizeof(text_) - length_, "%s[%d]", part, index);

            if (n > 0) {
                length_ = std::min(length_ + static_cast<size_t>(n), sizeof(text_) - 1);
            }

            return before;
        }

        void Cut(size_t length) {
            length_ = length;
            text_[length_] = 0;
        }

        const char* Text() const { return text_; }

    private:
        char text_[128] = "";
        size_t length_ = 0;
    };

    // A visitor that writes each field as its columns: their names for the header (`kNames`), or their
    // values for a row. With `empty`, a row's columns are written empty (the player isn't in the scoring).
    template <bool kNames>
    class Columns {
    public:
        explicit Columns(Line* line) : line_(line) {}

        void SetEmpty(bool empty) { empty_ = empty; }

        // The fields until Leave belong to `part` (`mWheel[i].`, or `telemetry.` with no index).
        void Enter(const char* part, int index = -1) {
            marks_[depth_++] = name_.Add(part, index);
            name_.Add(".");
        }

        void Leave() { name_.Cut(marks_[--depth_]); }

        template <class T>
        void Field(const char* name, const T& value) {
            const size_t mark = name_.Add(name);
            Put(value);
            name_.Cut(mark);
        }

        template <class T>
        void Reserved(const T&) {}

    private:
        template <class T>
        void Put(const T& value) {
            if constexpr (std::is_same_v<T, TelemVect3>) {
                Part(".x", value.x);
                Part(".y", value.y);
                Part(".z", value.z);
            } else if constexpr (std::is_array_v<T> && std::is_same_v<std::remove_extent_t<T>, char>) {
                Text(value, std::extent_v<T>);
            } else if constexpr (std::is_array_v<T>) {
                for (size_t i = 0; i < std::extent_v<T>; i++) {
                    const size_t mark = name_.Add("", static_cast<int>(i));
                    Put(value[i]);
                    name_.Cut(mark);
                }
            } else {
                Number(value);
            }
        }

        void Part(const char* part, double value) {
            const size_t mark = name_.Add(part);
            Number(value);
            name_.Cut(mark);
        }

        // Starts the column. True if its value follows: in a row, unless the row's columns are empty.
        bool Begin() {
            line_->Column();

            if constexpr (kNames) {
                line_->Text(name_.Text());

                return false;
            }

            return !empty_;
        }

        template <class T>
        void Number(T value) {
            if (!Begin()) {
                return;
            }

            if constexpr (std::is_same_v<T, bool>) {
                line_->Put(value ? '1' : '0');
            } else if constexpr (std::is_enum_v<T>) {
                line_->Number(static_cast<int>(value));
            } else if constexpr (sizeof(T) == 1) {
                line_->Number(static_cast<int>(value));  // signed or unsigned char: a number, not a letter
            } else {
                line_->Number(value);
            }
        }

        // A text of LMU's, up to its end or `size`, quoted for CSV: a quote doubled, a control character
        // as a space.
        void Text(const char* text, size_t size) {
            if (!Begin()) {
                return;
            }

            line_->Put('"');

            for (size_t i = 0; i < size && text[i]; i++) {
                const char c = text[i];

                if (c == '"') {
                    line_->Put('"');
                }

                line_->Put(static_cast<unsigned char>(c) < 0x20 ? ' ' : c);
            }

            line_->Put('"');
        }

        Line* line_;
        ColumnName name_;
        size_t marks_[4] = {};
        int depth_ = 0;
        bool empty_ = false;
    };

    // A visitor that notes the bytes of a struct that no field covers. Padding isn't a gap: LMU's structs
    // are packed to 4 bytes, so a field starts at the next multiple of its alignment, or of 4 if that is
    // less.
    class Coverage {
    public:
        Coverage(const void* base, size_t size, const char* structName, std::string* missing)
            : base_(static_cast<const char*>(base)),
              size_(size),
              structName_(structName),
              missing_(missing) {}

        void Enter(const char*, int = -1) {}
        void Leave() {}

        template <class T>
        void Field(const char*, const T& value) {
            Cover(&value, sizeof(T), Packed(alignof(T)));
        }

        template <class T>
        void Reserved(const T& value) {
            Cover(&value, sizeof(T), Packed(alignof(T)));
        }

        void Finish() { Gap(size_, kPack); }

    private:
        static constexpr size_t kPack = 4;

        static size_t Packed(size_t alignment) { return alignment < kPack ? alignment : kPack; }

        void Cover(const void* at, size_t size, size_t alignment) {
            const size_t offset = static_cast<size_t>(static_cast<const char*>(at) - base_);
            Gap(offset, alignment);
            end_ = offset + size;
        }

        // Notes the bytes from the end of the last field to `to`, if more than the padding before a field
        // of `alignment`.
        void Gap(size_t to, size_t alignment) {
            const size_t padded = (end_ + alignment - 1) / alignment * alignment;

            if (to <= padded) {
                return;
            }

            char text[96];

            snprintf(
                text,
                sizeof(text),
                "%s%s: %zu byte(s) at %zu",
                missing_->empty() ? "" : ", ",
                structName_,
                to - end_,
                end_
            );

            *missing_ += text;
        }

        const char* const base_;
        const size_t size_;
        const char* const structName_;
        std::string* const missing_;
        size_t end_ = 0;
    };

    // Writes the header (kNames) or a row of `telemetry` and `scoring` (null: empty columns) into `line`.
    template <bool kNames>
    size_t
    WriteLine(double t, const TelemInfoV01& telemetry, const VehicleScoringInfoV01* scoring, Line* line) {
        static const VehicleScoringInfoV01 kNoScoring = {};
        Columns<kNames> columns(line);

        line->Column();

        if constexpr (kNames) {
            line->Text("t");
        } else {
            line->Number(t);
        }

        columns.Enter("telemetry");
        VisitTelemetry(telemetry, columns);
        columns.Leave();

        columns.SetEmpty(!scoring);
        columns.Enter("scoring");
        VisitScoring(scoring ? *scoring : kNoScoring, columns);
        columns.Leave();

        return line->Finish();
    }

}

size_t LmuFullTelemetryHeader(char* out, size_t size) {
    static const TelemInfoV01 kNoTelemetry = {};
    Line line(out, size);

    return WriteLine<true>(0, kNoTelemetry, nullptr, &line);
}

size_t LmuFullTelemetryRow(
    double t,
    const TelemInfoV01& telemetry,
    const VehicleScoringInfoV01* scoring,
    char* out,
    size_t size
) {
    Line line(out, size);

    return WriteLine<false>(t, telemetry, scoring, &line);
}

std::string LmuFullTelemetryMissing() {
    static const TelemInfoV01 kTelemetry = {};
    static const VehicleScoringInfoV01 kScoring = {};
    std::string missing;

    Coverage telemetry(&kTelemetry, sizeof(kTelemetry), "TelemInfoV01", &missing);
    VisitTelemetry(kTelemetry, telemetry);
    telemetry.Finish();

    Coverage scoring(&kScoring, sizeof(kScoring), "VehicleScoringInfoV01", &missing);
    VisitScoring(kScoring, scoring);
    scoring.Finish();

    return missing;
}
