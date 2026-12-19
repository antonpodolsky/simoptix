// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "pipeline_output_fixture.h"

#include <windows.h>
#include <bcrypt.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>

#include "golden.h"

namespace fs = std::filesystem;
using namespace pipeline_replay;

namespace {

    constexpr const char*
        kExpectedHeader = "# The SHA-256 of each run of `pipeline_replay --golden`, and "
                          "its label. Written by the Pipeline\n"
                          "# output test (pipeline_output_test.cpp), which compares with it.\n";

    // The SHA-256 of `text`, in lowercase hex.
    bool Sha256(const std::string& text, std::string* digest, std::string* error) {
        std::vector<unsigned char> input(text.begin(), text.end());  // BCryptHash takes no const bytes
        unsigned char hash[32];

        const NTSTATUS status = BCryptHash(
            BCRYPT_SHA256_ALG_HANDLE,
            nullptr,
            0,
            input.data(),
            static_cast<ULONG>(input.size()),
            hash,
            sizeof(hash)
        );

        if (!BCRYPT_SUCCESS(status)) {
            *error = "BCryptHash failed (" + std::to_string(status) + ")";
            return false;
        }

        digest->clear();

        for (unsigned char byte : hash) {
            char pair[3];
            snprintf(pair, sizeof(pair), "%02x", byte);
            *digest += pair;
        }

        return true;
    }

    fs::path OutFolder() {
        return E2eFolder() / "out" / "pipeline_output";
    }

    // The digest of the run `label`, or null when `output` doesn't have it.
    const std::string* DigestOf(const PipelineOutput& output, const std::string& label) {
        for (const PipelineOutput::Run& run : output.runs) {
            if (run.label == label) {
                return &run.digest;
            }
        }

        return nullptr;
    }

}

PipelineOutput PipelineOutputTest::ReadExpectedOutput() {
    PipelineOutput expected;
    std::ifstream file(E2eFolder() / "pipeline_replay" / "golden_expected.txt");

    for (std::string line; std::getline(file, line);) {
        const size_t space = line.find(' ');

        if (line.empty() || line[0] == '#' || space == std::string::npos) {
            continue;
        }

        expected.runs.push_back({line.substr(space + 1), line.substr(0, space)});
    }

    if (expected.runs.empty()) {
        expected.error = "golden_expected.txt was not read";
    }

    return expected;
}

PipelineOutput PipelineOutputTest::RunPipeline() {
    PipelineOutput output;
    std::vector<std::unique_ptr<Input>> inputs;

    if (!LoadInputs((E2eFolder() / "replay").string(), &inputs, &output.error)) {
        return output;
    }

    std::error_code ec;
    fs::create_directories(OutFolder(), ec);

    if (ec) {
        output.error = OutFolder().string() + " was not created: " + ec.message();
        return output;
    }

    fs::remove(OutFolder() / "golden_expected.txt", ec);  // an earlier run's

    if (ec) {
        output.error = "an earlier golden_expected.txt was not deleted: " + ec.message();
        return output;
    }

    std::ofstream golden(OutFolder() / "golden.txt", std::ios::binary);

    for (const GoldenRun& run : GoldenRuns(inputs)) {
        const std::string outputs = GoldenOutput(run);
        std::string digest;

        if (!Sha256(outputs, &digest, &output.error)) {
            return output;
        }

        golden << "# " << run.label << "\n" << outputs;
        output.runs.push_back({run.label, digest});
    }

    golden.close();

    if (!golden) {
        output.error = "the golden file was not written: " + (OutFolder() / "golden.txt").string();
        return output;
    }

    RecordProperty("runs", static_cast<int>(output.runs.size()));
    printf("%zu runs written to %s\n", output.runs.size(), (OutFolder() / "golden.txt").string().c_str());
    output_ = output;

    return output;
}

void PipelineOutputTest::TearDown() {
    if (!HasFailure() || output_.runs.empty()) {
        return;
    }

    std::ofstream file(OutFolder() / "golden_expected.txt", std::ios::binary);
    file << kExpectedHeader;

    for (const PipelineOutput::Run& run : output_.runs) {
        file << run.digest << " " << run.label << "\n";
    }

    file.close();
    ASSERT_TRUE(file) << "the new golden_expected.txt was not written";

    printf(
        "The golden_expected.txt of this output: %s. If the change is meant, commit the one "
        "that the Pipeline output check on GitHub uploads: a build with another compiler can "
        "differ in the last bits with nothing changed.\n",
        (OutFolder() / "golden_expected.txt").string().c_str()
    );
}

std::string ChangedRuns(const PipelineOutput& before, const PipelineOutput& after) {
    std::string changed;

    for (const PipelineOutput::Run& run : after.runs) {
        const std::string* const digest = DigestOf(before, run.label);
        changed += digest && *digest != run.digest ? "\n  " + run.label : "";
    }

    return changed;
}

std::string RunsOnlyIn(const PipelineOutput& output, const PipelineOutput& other) {
    std::string labels;

    for (const PipelineOutput::Run& run : output.runs) {
        labels += DigestOf(other, run.label) ? "" : "\n  " + run.label;
    }

    return labels;
}
