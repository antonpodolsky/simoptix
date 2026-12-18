// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// pipeline_output: the Pipeline output test, a GoogleTest test. It writes the golden file (golden.h), the
// same as pipeline_replay --golden, into vr_mirror\e2e\out\pipeline_output\golden.txt, and compares the
// SHA-256 of each run's outputs with golden_expected.txt, beside this file. Each run that changed, was
// added or is gone fails it. Then it also writes the golden_expected.txt of this output beside the golden
// file.
//
// golden_expected.txt is the output as GitHub's runners build it. Another compiler rounds some values in
// the last bits differently, so a build elsewhere can differ from it with nothing changed. A change that is
// meant takes the golden_expected.txt that the failed Pipeline output check uploads, and commits it with
// the change.
//
// Usage: pipeline_output.exe [GoogleTest's options], from anywhere.
#include <windows.h>
#include <bcrypt.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "golden.h"

namespace fs = std::filesystem;
using namespace pipeline_replay;

namespace {

    constexpr const char* kExpectedHeader = "# The SHA-256 of each run of `pipeline_replay --golden`, and "
                                            "its label. Written by the Pipeline\n"
                                            "# output test (pipeline_output.cpp), which compares with it.\n";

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

    // golden_expected.txt: each run's SHA-256 by its label, and the labels in the file's order.
    struct Expected {
        std::map<std::string, std::string> digests;
        std::vector<std::string> order;
    };

    Expected ReadExpected(const fs::path& path) {
        Expected expected;
        std::ifstream file(path);

        for (std::string line; std::getline(file, line);) {
            const size_t space = line.find(' ');

            if (line.empty() || line[0] == '#' || space == std::string::npos) {
                continue;
            }

            const std::string label = line.substr(space + 1);
            expected.digests[label] = line.substr(0, space);
            expected.order.push_back(label);
        }

        return expected;
    }

    TEST(PipelineOutput, SameAsExpected) {
        const fs::path e2e = E2eFolder();
        const fs::path out = e2e / "out" / "pipeline_output";
        const Expected expected = ReadExpected(e2e / "pipeline_replay" / "golden_expected.txt");
        ASSERT_FALSE(expected.order.empty()) << "golden_expected.txt was not read";

        std::vector<std::unique_ptr<Input>> inputs;
        std::string error;
        ASSERT_TRUE(LoadInputs((e2e / "replay").string(), &inputs, &error)) << error;
        const std::vector<GoldenRun> runs = GoldenRuns(inputs);

        std::error_code ec;
        fs::create_directories(out, ec);
        ASSERT_FALSE(ec) << out.string() << " was not created: " << ec.message();
        fs::remove(out / "golden_expected.txt", ec);  // an earlier run's
        ASSERT_FALSE(ec) << "an earlier golden_expected.txt was not deleted: " << ec.message();

        std::ofstream golden(out / "golden.txt", std::ios::binary);
        std::string newExpected = kExpectedHeader;
        std::set<std::string> labels;
        bool changed = false;

        for (const GoldenRun& run : runs) {
            const std::string outputs = GoldenOutput(run);
            std::string digest;
            ASSERT_TRUE(Sha256(outputs, &digest, &error)) << error;
            golden << "# " << run.label << "\n" << outputs;
            newExpected += digest + " " + run.label + "\n";
            labels.insert(run.label);
            const auto found = expected.digests.find(run.label);

            if (found == expected.digests.end()) {
                ADD_FAILURE() << "a new run, not in golden_expected.txt: " << run.label;
                changed = true;
                continue;
            }

            EXPECT_EQ(digest, found->second) << "the outputs changed in the run " << run.label;
            changed = changed || digest != found->second;
        }

        for (const std::string& label : expected.order) {
            if (!labels.count(label)) {
                ADD_FAILURE() << "a run of golden_expected.txt is gone: " << label;
                changed = true;
            }
        }

        golden.close();
        ASSERT_TRUE(golden) << "the golden file was not written: " << (out / "golden.txt").string();
        RecordProperty("runs", static_cast<int>(runs.size()));
        printf("%zu runs written to %s\n", runs.size(), (out / "golden.txt").string().c_str());

        if (changed) {
            std::ofstream file(out / "golden_expected.txt", std::ios::binary);
            file << newExpected;
            file.close();
            ASSERT_TRUE(file) << "the new golden_expected.txt was not written";

            printf(
                "The golden_expected.txt of this output: %s. If the change is meant, commit the one "
                "that the Pipeline output check on GitHub uploads: a build with another compiler can "
                "differ in the last bits with nothing changed.\n",
                (out / "golden_expected.txt").string().c_str()
            );
        }
    }

}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);

    return RUN_ALL_TESTS();
}
