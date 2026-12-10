#include <set>
#include <string_view>

#include "domain/Issue.hpp"
#include "TestHarness.hpp"

using sensorqc::Issue;
using sensorqc::IssueType;
using sensorqc::kAllIssueTypes;

TEST_CASE("IssueType: every type has a non-empty name and label") {
    for (const IssueType type : kAllIssueTypes) {
        CHECK(!sensorqc::toString(type).empty());
        CHECK(!sensorqc::label(type).empty());
    }
}

TEST_CASE("IssueType: machine names are unique") {
    std::set<std::string_view> names;
    for (const IssueType type : kAllIssueTypes) {
        names.insert(sensorqc::toString(type));
    }
    CHECK(names.size() == kAllIssueTypes.size());
}

TEST_CASE("IssueType: labels are unique") {
    std::set<std::string_view> labels;
    for (const IssueType type : kAllIssueTypes) {
        labels.insert(sensorqc::label(type));
    }
    CHECK(labels.size() == kAllIssueTypes.size());
}

TEST_CASE("IssueType: confirmed and inferred missing have distinct, stable names") {
    CHECK(sensorqc::toString(IssueType::MissingSequence) == "missing_sequence");
    CHECK(sensorqc::toString(IssueType::InferredMissing) == "inferred_missing");
}

TEST_CASE("Issue: default-constructed issue has safe values") {
    const Issue issue{};
    CHECK(issue.streamId.empty());
    CHECK(issue.sequenceFrom == 0);
    CHECK(issue.sequenceTo == 0);
    CHECK(issue.count == 1);
    CHECK(issue.detail.empty());
}