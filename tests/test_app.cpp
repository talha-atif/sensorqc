#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "App.hpp"
#include "TestHarness.hpp"

using sensorqc::App;
using sensorqc::ExitCode;

namespace {

class TempFile {
public:
    TempFile(const std::string& name, const std::string& content)
        : path_(std::filesystem::temp_directory_path() / name) {
        std::ofstream file(path_);
        file << content;
    }
    ~TempFile() { std::filesystem::remove(path_); }

    TempFile(const TempFile&) = delete;  // exactly one owner of the file
    TempFile& operator=(const TempFile&) = delete;

    [[nodiscard]] std::string path() const { return path_.string(); }

private:
    std::filesystem::path path_;
};

struct RunResult {
    ExitCode code;
    std::string out;
    std::string err;
};

RunResult runApp(const std::vector<std::string>& args) {
    std::ostringstream out;
    std::ostringstream err;
    const ExitCode code = App{}.run(args, out, err);
    return {code, out.str(), err.str()};
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

TEST_CASE("App: --help prints the version and usage and succeeds") {
    const RunResult result = runApp({"--help"});
    CHECK(result.code == ExitCode::Clean);
    CHECK(contains(result.out, "sensorqc " + std::string(App::version())));
    CHECK(contains(result.out, "Usage:"));
    CHECK(result.err.empty());
}

TEST_CASE("App: command-line errors exit with Error and show the usage on stderr") {
    const RunResult noFiles = runApp({});
    CHECK(noFiles.code == ExitCode::Error);
    CHECK(contains(noFiles.err, "no input files"));
    CHECK(contains(noFiles.err, "Usage:"));

    CHECK(runApp({"--colour", "a.csv"}).code == ExitCode::Error);
}

TEST_CASE("App: an input file that cannot be opened exits with Error") {
    const RunResult result = runApp({"no/such/file.csv"});
    CHECK(result.code == ExitCode::Error);
    CHECK(contains(result.err, "cannot open input file"));
}

TEST_CASE("App: clean data exits with Clean") {
    const TempFile csv("sensorqc_app_clean.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n"
                       "IMU,2,10,1.0\n");
    const RunResult result = runApp({"--interval", "IMU=10", csv.path()});
    CHECK(result.code == ExitCode::Clean);
    CHECK(contains(result.out, "RESULT: no irregularities found"));
}

TEST_CASE("App: irregular data exits with IssuesFound and is reported") {
    const TempFile csv("sensorqc_app_gap.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n"
                       "IMU,3,20,1.0\n");
    const RunResult result = runApp({"--interval", "IMU=10", csv.path()});
    CHECK(result.code == ExitCode::IssuesFound);
    CHECK(contains(result.out, "1 record in 1 range"));
}

TEST_CASE("App: a malformed row alone counts as an issue") {
    const TempFile csv("sensorqc_app_bad.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n"
                       "IMU,2,oops,1.0\n");
    const RunResult result = runApp({csv.path()});
    CHECK(result.code == ExitCode::IssuesFound);
    CHECK(contains(result.out, "invalid timestamp 'oops'"));
}

TEST_CASE("App: --export writes the irregularities to a CSV file") {
    const TempFile csv("sensorqc_app_export_in.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n"
                       "IMU,3,20,1.0\n");
    const auto exportPath = std::filesystem::temp_directory_path() / "sensorqc_app_export_out.csv";

    const RunResult result =
        runApp({"--interval", "IMU=10", "--export", exportPath.string(), csv.path()});
    CHECK(result.code == ExitCode::IssuesFound);
    CHECK(contains(result.out, "Irregularities exported to"));

    std::ifstream exported(exportPath);
    const std::string content((std::istreambuf_iterator<char>(exported)),
                              std::istreambuf_iterator<char>());
    exported.close();
    std::filesystem::remove(exportPath);

    CHECK(contains(content, "stream,type,sequence_from"));
    CHECK(contains(content, "IMU,missing_sequence,2,2,"));
}

TEST_CASE("App: an export file that cannot be written exits with Error") {
    const TempFile csv("sensorqc_app_export_bad.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n");
    const RunResult result = runApp({"--export", "no/such/dir/out.csv", csv.path()});
    CHECK(result.code == ExitCode::Error);
    CHECK(contains(result.err, "cannot write export file"));
}

TEST_CASE("App: refuses to export onto an input file and leaves it untouched") {
    const std::string content =
        "stream_id,sequence,timestamp,v\n"
        "IMU,1,0,1.0\n"
        "IMU,3,20,1.0\n";
    const TempFile csv("sensorqc_app_export_self.csv", content);

    const auto path = std::filesystem::path(csv.path());
    const std::string otherSpelling = (path.parent_path() / "." / path.filename()).string();

    const RunResult result = runApp({"--export", otherSpelling, csv.path()});
    CHECK(result.code == ExitCode::Error);
    CHECK(contains(result.err, "is also the input file"));

    std::ifstream file(csv.path());
    const std::string after((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    CHECK(after == content);
}

TEST_CASE("App: a recording without data rows is an error, not 'no irregularities'") {
    const TempFile csv("sensorqc_app_header_only.csv", "stream_id,sequence,timestamp,v\n");
    const RunResult result = runApp({csv.path()});
    CHECK(result.code == ExitCode::Error);
    CHECK(contains(result.err, "has a header but no data rows"));
    CHECK(!contains(result.out, "no irregularities found"));
}

TEST_CASE("App: a directory is rejected as input file and as config file") {
    const std::string directory = std::filesystem::temp_directory_path().string();
    const TempFile csv("sensorqc_app_dir_check.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n");

    const RunResult input = runApp({directory});
    CHECK(input.code == ExitCode::Error);
    CHECK(contains(input.err, "is a directory, not a CSV file"));

    const RunResult config = runApp({"--config", directory, csv.path()});
    CHECK(config.code == ExitCode::Error);
    CHECK(contains(config.err, "is a directory"));
}

TEST_CASE("App: a failed write to the export file is reported") {
    if (!std::filesystem::exists("/dev/full")) {
        return;  // Linux only: every write to /dev/full fails with "disk full"
    }
    const TempFile csv("sensorqc_app_export_full.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n"
                       "IMU,3,20,1.0\n");
    const RunResult result = runApp({"--export", "/dev/full", csv.path()});
    CHECK(result.code == ExitCode::Error);
    CHECK(contains(result.err, "could not write all data to export file"));
}

TEST_CASE("App: refuses to export onto the configuration file and leaves it untouched") {
    const std::string settings = "interval.IMU = 10\n";
    const TempFile config("sensorqc_app_export_cfg.cfg", settings);
    const TempFile csv("sensorqc_app_export_cfg.csv",
                       "stream_id,sequence,timestamp,v\n"
                       "IMU,1,0,1.0\n");

    const RunResult result =
        runApp({"--config", config.path(), "--export", config.path(), csv.path()});
    CHECK(result.code == ExitCode::Error);
    CHECK(contains(result.err, "is also the configuration file"));

    std::ifstream file(config.path());
    const std::string after((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    CHECK(after == settings);
}
