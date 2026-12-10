#pragma once
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "domain/Record.hpp"

namespace sensorqc {

class Stream {
public:
    explicit Stream(std::string id);

    void add(Record record);

    [[nodiscard]] const std::string& id() const noexcept { return id_; }
    [[nodiscard]] const std::vector<Record>& records() const noexcept { return records_; }
    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    [[nodiscard]] bool empty() const noexcept { return records_.empty(); }

private:
    std::string id_;
    std::vector<Record> records_;
};

class StreamSet {
public:
    using Container = std::map<std::string, Stream, std::less<>>;
    using const_iterator = Container::const_iterator;

    void add(Record record);

    void add(std::vector<Record> records);

    [[nodiscard]] const Stream* find(std::string_view id) const noexcept;

    [[nodiscard]] std::size_t size() const noexcept { return streams_.size(); }
    [[nodiscard]] bool empty() const noexcept { return streams_.empty(); }
    [[nodiscard]] std::size_t totalRecords() const noexcept;

    [[nodiscard]] const_iterator begin() const noexcept { return streams_.begin(); }
    [[nodiscard]] const_iterator end() const noexcept { return streams_.end(); }

private:
    Container streams_;
};

}  // namespace sensorqc