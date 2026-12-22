// SPDX-License-Identifier: MIT
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/diagnostics/sha256.h>

#include <chrono>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

void require(bool condition, const char *message) {
    if (!condition) throw std::runtime_error(message);
}

std::string read_file(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "could not read test output");
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

std::string hash_file(const fs::path &path) {
    const std::string content = read_file(path);
    pvz2native::diagnostics::Sha256 hash;
    hash.update(content.data(), content.size());
    char digest[65];
    hash.hexdigest(digest, sizeof(digest));
    return digest;
}

void verify_seal(const fs::path &path) {
    const std::string content = read_file(path);
    const std::size_t footer = content.rfind("# end: ");
    require(footer != std::string::npos, "segment footer missing");
    const std::size_t hash_pos = content.find("sha256=", footer);
    require(hash_pos != std::string::npos, "segment SHA-256 missing");
    const std::string expected = content.substr(hash_pos + 7, 64);
    pvz2native::diagnostics::Sha256 hash;
    hash.update(content.data(), footer);
    char actual[65];
    hash.hexdigest(actual, sizeof(actual));
    require(expected == actual, "segment SHA-256 does not match");
}

std::vector<fs::path> session_files(const fs::path &directory, const std::string &prefix) {
    std::vector<fs::path> files;
    for (const auto &entry : fs::directory_iterator(directory)) {
        const std::string name = entry.path().filename().string();
        if (entry.is_regular_file() && name.rfind(prefix, 0) == 0 &&
            (entry.path().extension() == ".log")) {
            files.push_back(entry.path());
        }
    }
    return files;
}

void verify_previous(const std::map<fs::path, std::string> &known) {
    for (const auto &entry : known)
        require(hash_file(entry.first) == entry.second, "an older session segment was modified");
}

std::string write_session(const fs::path &directory, const char *base, unsigned session_index,
                          std::map<fs::path, std::string> *known) {
    const fs::path requested = directory / base;
    pvz2_event_log_set_options(PVZ2_EVENT_LOG_FORENSIC, "", "", 4096);
    pvz2_event_log_open(requested.string().c_str());
    require(pvz2_event_log_enabled() == 1, "session logger did not open");
    const std::uint32_t session_id = pvz2_event_log_session_id();
    require(session_id != 0, "session id is zero");
    char actual_path[1024];
    pvz2_event_log_path(actual_path, sizeof(actual_path));
    const fs::path active_path(actual_path);
    require(active_path.filename().string().find(
                "_" + [&] {
                    char id[9];
                    std::snprintf(id, sizeof(id), "%08x", session_id);
                    return std::string(id);
                }()) != std::string::npos,
            "session id is not present in the log name");
    const std::string prefix = active_path.stem().string();

    verify_previous(*known);
    for (unsigned i = 0; i < 160; ++i) {
        pvz2_event_log_printf("SESSION", "session_marker", "session=%u event=%u", session_index, i);
    }
    pvz2_event_log_close();

    const std::vector<fs::path> files = session_files(directory, prefix);
    require(files.size() >= 2, "the session did not rotate into multiple segments");
    for (const fs::path &file : files) {
        verify_seal(file);
        known->emplace(file, hash_file(file));
    }
    verify_previous(*known);
    return prefix;
}

void test_three_sessions(const fs::path &directory) {
    std::map<fs::path, std::string> known;
    const std::string first = write_session(directory, "log.log", 1, &known);
    const std::size_t first_count = known.size();
    const std::string second = write_session(directory, "log.log", 2, &known);
    const std::size_t second_count = known.size() - first_count;
    const std::string third = write_session(directory, "log.log", 3, &known);
    const std::size_t third_count = known.size() - first_count - second_count;
    require(first != second && second != third && first != third, "session names were reused");
    require(first_count > 1 && second_count > 1 && third_count > 1,
            "one of the sessions did not retain all rotated parts");
    verify_previous(known);
}

void test_recent_snapshot(const fs::path &directory) {
    pvz2_event_log_set_options(PVZ2_EVENT_LOG_FORENSIC, "", "", 0);
    const fs::path base = directory / "recent.log";
    pvz2_event_log_open(base.string().c_str());
    require(pvz2_event_log_enabled() == 1, "snapshot session logger did not open");
    for (unsigned i = 0; i < 600; ++i)
        pvz2_event_log_printf("SESSION", "recent_event", "index=%u", i);
    const fs::path snapshot = directory / "recent.snapshot";
    pvz2_event_log_snapshot(snapshot.string().c_str());
    const std::string content = read_file(snapshot);
    require(content.find("events=512") != std::string::npos, "snapshot does not contain 512 events");
    require(content.find("index=87") == std::string::npos, "snapshot retained a stale event");
    require(content.find("index=88") != std::string::npos &&
                content.find("index=599") != std::string::npos,
            "snapshot omitted the newest 512-event window");
    pvz2_event_log_close();
}

void test_open_and_write_failures(const fs::path &directory) {
    pvz2_event_log_test_fail_next(PVZ2_EVENT_LOG_TEST_FAIL_OPEN);
    const fs::path failed_open = directory / "open-failure.log";
    pvz2_event_log_open(failed_open.string().c_str());
    pvz2_event_log_write("ERROR", "lost_on_open", "");
    pvz2_event_log_stats stats{};
    pvz2_event_log_get_stats(&stats);
    require(stats.write_errors == 1 && stats.lost_events == 1,
            "open failure was not reflected in the counters");
    pvz2_event_log_close();

    pvz2_event_log_set_options(PVZ2_EVENT_LOG_FORENSIC, "", "", 0);
    const fs::path write_path = directory / "write-failure.log";
    pvz2_event_log_open(write_path.string().c_str());
    require(pvz2_event_log_enabled() == 1, "write-failure session did not open");
    pvz2_event_log_test_fail_next(PVZ2_EVENT_LOG_TEST_FAIL_WRITE);
    pvz2_event_log_write("ERROR", "injected_write_failure", "");
    pvz2_event_log_get_stats(&stats);
    require(stats.write_errors == 1 && stats.lost_events == 1,
            "event write failure was not counted as lost");
    char active[1024];
    pvz2_event_log_path(active, sizeof(active));
    pvz2_event_log_close();
    require(read_file(active).find("lost_events=1") != std::string::npos,
            "write failure was omitted from the footer");
}

void test_rotation_snapshot_and_close_failures(const fs::path &directory) {
    pvz2_event_log_set_options(PVZ2_EVENT_LOG_FORENSIC, "", "", 1);
    const fs::path rotation_path = directory / "rotation-failure.log";
    pvz2_event_log_open(rotation_path.string().c_str());
    pvz2_event_log_test_fail_next(PVZ2_EVENT_LOG_TEST_FAIL_ROTATION);
    pvz2_event_log_write("SESSION", "rotation_attempt_one", "");
    pvz2_event_log_write("SESSION", "rotation_attempt_two", "");
    pvz2_event_log_stats stats{};
    pvz2_event_log_get_stats(&stats);
    require(stats.write_errors == 1 && stats.lost_events == 0 && stats.rotations >= 1,
            "rotation failure did not preserve the active log correctly");
    char active[1024];
    pvz2_event_log_path(active, sizeof(active));
    pvz2_event_log_close();
    for (const fs::path &file : session_files(directory, fs::path(active).stem().string()))
        verify_seal(file);

    pvz2_event_log_set_options(PVZ2_EVENT_LOG_FORENSIC, "", "", 0);
    const fs::path snapshot_base = directory / "snapshot-failure.log";
    pvz2_event_log_open(snapshot_base.string().c_str());
    pvz2_event_log_write("SESSION", "snapshot_test", "");
    pvz2_event_log_test_fail_next(PVZ2_EVENT_LOG_TEST_FAIL_SNAPSHOT);
    pvz2_event_log_snapshot((directory / "failed.snapshot").string().c_str());
    pvz2_event_log_get_stats(&stats);
    require(stats.snapshot_errors == 1 && stats.lost_events == 0,
            "snapshot failure was counted as a lost event");
    pvz2_event_log_snapshot((directory / "successful.snapshot").string().c_str());
    pvz2_event_log_test_fail_next(PVZ2_EVENT_LOG_TEST_FAIL_CLOSE);
    pvz2_event_log_close();
    pvz2_event_log_get_stats(&stats);
    require(stats.write_errors == 1 && stats.lost_events == 0,
            "close failure counters are inconsistent");
}

}  // namespace

int main(int argc, char **argv) {
    try {
        require(argc == 2, "expected output directory argument");
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        const fs::path output = fs::path(argv[1]) / ("run-" + std::to_string(now));
        fs::create_directories(output);
        test_three_sessions(output);
        test_recent_snapshot(output);
        test_open_and_write_failures(output);
        test_rotation_snapshot_and_close_failures(output);
        std::cout << "event_log_tests: PASS; output=" << output.string() << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "event_log_tests: FAIL: " << error.what() << '\n';
        return 1;
    }
}
