#include "core/servers/ComputeServer.h"
#include "core/servers/DatabaseServer.h"
#include "core/servers/NetworkServer.h"
#include "core/servers/CompressionServer.h"
#include <fstream>
#include <limits>
#include <cmath>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <unordered_set>
#include "io/file_loading.h"
#include "core/servers/Server.h"
#include "core/Request.h"
#include "errors/FileError.h"
#include "errors/ConfigurationError.h"
namespace {
double readNumber(const nlohmann::json& item, const char* field) {
    const auto& value = item.at(field);
    if (!value.is_number()) {
        throw ConfigurationError(std::string(field) + " must be a number.");
    }
    const double result = value.get<double>();
    if (!std::isfinite(result)) {
        throw ConfigurationError(std::string(field) + " must be finite.");
    }
    return result;
}

int readInteger(const nlohmann::json& item, const char* field) {
    const auto& value = item.at(field);
    if (!value.is_number_integer()) {
        throw ConfigurationError(std::string(field) + " must be an integer.");
    }
    if (value.is_number_unsigned()) {
        if (value.get<nlohmann::json::number_unsigned_t>() > static_cast<nlohmann::json::number_unsigned_t>(std::numeric_limits<int>::max())) {
            throw ConfigurationError(std::string(field) + " is outside the int range.");
        }
    } else {
        const auto number = value.get<nlohmann::json::number_integer_t>();
        if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max()) {
            throw ConfigurationError(std::string(field) + " is outside the int range.");
        }
    }
    return value.get<int>();
    }
}


std::ifstream fileLoading::loadFromFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        throw FileError("Could not open file: " + filename);
    }
    return file;
}
std::ofstream fileLoading::saveToFile(const std::string& filename){
    std::ofstream file(filename);
    if(!file.is_open()){
        throw FileError("Could not open file: " + filename);
    }
    return file;
}

std::vector<std::unique_ptr<Server>> fileLoading::loadServersFromFile(std::istream &file) try {
    nlohmann::json data;
    file >> data;
    if (!data.is_array()) {
        throw ConfigurationError("Server data must be a JSON array.");
    }

    std::vector<std::unique_ptr<Server>> servers;
    std::unordered_set<int> serverIds;
    for (const auto& item : data) {
        const int id = readInteger(item, "id");
        if (!serverIds.insert(id).second) {
            throw ConfigurationError("Duplicate server ID: " + std::to_string(id));
        }
        const double speed = readNumber(item, "processing_speed");
        const int queueLimit = readInteger(item, "waiting_queue_limit");
        const int capacity = readInteger(item, "capacity");
        const auto type = item.value("type", std::string("compute"));
        if (type == "compute") {
            servers.push_back(std::make_unique<ComputeServer>(id, speed, queueLimit, capacity));
        } else if (type == "database") {
            servers.push_back(std::make_unique<DatabaseServer>(
                id, speed, queueLimit, capacity, readNumber(item, "access_time")));
        } else if (type == "network") {
            servers.push_back(std::make_unique<NetworkServer>(
                id, speed, queueLimit, capacity, readNumber(item, "bandwidth_bytes_per_second")));
        } else if (type == "compression") {
            servers.push_back(std::make_unique<CompressionServer>(
                id, speed, queueLimit, capacity, readNumber(item, "bandwidth_bytes_per_second"),
                readNumber(item, "compression_bytes_per_second"), readNumber(item, "compression_ratio")));
        } else {
            throw ConfigurationError("Unknown server type: " + type);
        }
    }
    return servers;
} catch (const nlohmann::json::exception& error) {
    throw ConfigurationError(std::string("Invalid server JSON: ") + error.what());
}

std::vector<Request> fileLoading::loadRequestsFromFile(std::istream &file) try {
    nlohmann::json data;
    file >> data;
    if (!data.is_array()) {
        throw ConfigurationError("Request data must be a JSON array.");
    }

    std::vector<Request> requests;
    std::unordered_set<int> requestIds;
    for (const auto& item : data) {
        const int id = readInteger(item, "id");
        if (!requestIds.insert(id).second) {
            throw ConfigurationError("Duplicate request ID: " + std::to_string(id));
        }
        requests.emplace_back(id,
                              readNumber(item, "arrival_time"),
                              readNumber(item, "work_units"),
                              item.contains("transfer_bytes") ? readNumber(item, "transfer_bytes") : 0.0,
                              item.contains("max_retries") ? readInteger(item, "max_retries") : 0,
                              item.contains("retry_delay") ? readNumber(item, "retry_delay") : 0.0);
    }
    return requests;
} catch (const nlohmann::json::exception& error) {
    throw ConfigurationError(std::string("Invalid request JSON: ") + error.what());
}
