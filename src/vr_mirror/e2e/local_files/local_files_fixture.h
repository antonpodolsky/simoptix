// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixtures of the local files test: each test's folder, with a test %LOCALAPPDATA% that holds older
// files, and the runs of OBS or of the fake game that loads the layer's DLL. A run returns what it left.
// Knows nothing about what the files must hold (local_files_expect.h).
#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "local_files_run.h"
#include "shared/e2e/private_obs.h"

namespace fs = std::filesystem;

// What the fixtures share: OBS and LMU must be closed, and each test gets its own empty folder.
class RunFolderTest : public testing::Test {
protected:
    void SetUp() override;

    // Both make older files. A file that isn't written is an error of the test's run.
    void MakeFile(const fs::path& file);
    void MakeOtherFiles(const fs::path& folder, const std::vector<const wchar_t*>& names);

    RunFiles files_;
};

// What the fake OpenXR game draws in each frame with Direct3D 11. The layer knows the GPU time only of a
// game that draws a scene.
enum class GameDraws { kOneTriangle, kScene };

// Runs the built plugins in the test's own OBS (src\shared\e2e\private_obs.h).
class LocalFilesTest : public RunFolderTest {
protected:
    // Also copies this build's plugins into the test's own OBS.
    void SetUp() override;

    // Both make `count` older files, and files of other names beside them, which must stay.
    void SeedOlderTraces(int count);
    void SeedOlderCrashDumps(int count);

    fs::path RecordingsFolder() const { return files_.recordings; }

    // The fake PVR runtime runs, but its game sends no frame.
    RunFiles RunObsWithoutGame(const ObsRun& setup) const;
    RunFiles RunObsWithPimaxGame(const ObsRun& setup) const;
    // The fake OpenXR game starts before OBS, and runs until OBS has closed. It writes the layer's log.
    RunFiles RunObsWithOpenXrGame(const ObsRun& setup, GameDraws draws = GameDraws::kOneTriangle) const;

private:
    RunFiles Run(ObsRun setup, double gameStartS) const;

    ObsCopy obs_;
};

// Runs the plugins while the fake LMU (src\shared\e2e\fake_lmu_process.h) publishes. Skips the test without
// the fake LMU: a build without LMU's headers has none, and its plugins read no game.
class LmuTest : public LocalFilesTest {
protected:
    void SetUp() override;

    // `options`: lmu_fake.exe's command line.
    RunFiles RunObsWithFakeLmu(const ObsRun& setup, const std::wstring& options) const;
};

class FullTelemetryTest : public LmuTest {
protected:
    // Makes `count` older files, and files of other names beside them, which must stay.
    void SeedOlderFullTelemetry(int count);

    // The fake LMU publishes a race.
    RunFiles RunObsWithRace(const ObsRun& setup) const;
    // The fake LMU is in its menus: it publishes one update, and then nothing.
    RunFiles RunObsWithMenus(const ObsRun& setup) const;
};

class CornerReferenceTest : public LmuTest {
protected:
    // Makes the reference of another car and track, and a file of another name, which must stay.
    void SeedOtherReferences();

    // The fake LMU drives laps of a track with three corners, its first lap from the line.
    RunFiles RunObsWithLaps(const ObsRun& setup) const;
};

// The loader's first call to the layer.
enum class Handshake { kNone, kRight, kOfAnotherLayer };

// Loads the built layer's DLL into a fake game. No source reads the layer's frames, so no reader has Debug
// on.
class LayerLogTest : public RunFolderTest {
protected:
    // Makes `count` older logs, and the logs with fixed names that older builds wrote, which must stay.
    void SeedOlderLayerLogs(int count);
    // Makes a log with the name of this second, and of each of the next ones, `seconds` in all.
    void SeedLayerLogsOfNextSeconds(int seconds);

    RunFiles RunGameWithLayer(Handshake handshake) const;
    // Two fake games that start at the same moment.
    RunFiles RunTwoGamesWithLayerAtOnce(Handshake handshake) const;
};
