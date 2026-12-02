#include "core/servers/DatabaseServer.h"
#include "errors/ConfigurationError.h"
#include <cmath>
#include <string>

DatabaseServer::DatabaseServer(int id, double processingSpeed, int waitingQueueLimit, int capacity, double accessTimeValue)
    : Server(id, processingSpeed, waitingQueueLimit, capacity) , accessTime(accessTimeValue) {
      if (accessTime < 0 || std::isnan(accessTime) || std::isinf(accessTime)) {
          throw ConfigurationError("Invalid access time for DatabaseServer: " + std::to_string(accessTime));
      }
    }

DatabaseServer::DatabaseServer(const DatabaseServer& other)
    : Server(other) , accessTime(other.accessTime) {
    }

double DatabaseServer::getAccessTime() const {
    return this->accessTime;
}

double DatabaseServer::calculateProcessingTime(const Request& request) const {
    return this->getAccessTime() + request.getWorkUnit() / getProcessingSpeed();
}

std::unique_ptr<Server> DatabaseServer::clone() const {
    return std::make_unique<DatabaseServer>(*this);
}

void DatabaseServer::printDetails(std::ostream& os) const {
    os << "Type: database | Access time: " << accessTime << " s\n";
}
