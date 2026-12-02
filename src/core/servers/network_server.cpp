#include "core/servers/NetworkServer.h"
#include "errors/ConfigurationError.h"
#include <cmath>

NetworkServer::NetworkServer(int id, double processingSpeed, int waitingQueueLimit, int capacity,
                             double bandwidth)
    : Server(id, processingSpeed, waitingQueueLimit, capacity),
      bandwidthBytesPerSecond(bandwidth) {
    if (!std::isfinite(bandwidthBytesPerSecond) || bandwidthBytesPerSecond <= 0.0) {
        throw ConfigurationError("Network bandwidth must be finite and positive.");
    }
}

double NetworkServer::getBandwidthBytesPerSecond() const {
    return bandwidthBytesPerSecond;
}

std::unique_ptr<Server> NetworkServer::clone() const {
    return std::make_unique<NetworkServer>(*this);
}

double NetworkServer::calculateProcessingTime(const Request& request) const {
    return request.getWorkUnit() / getProcessingSpeed()
         + request.getTransferBytes() / bandwidthBytesPerSecond;
}

void NetworkServer::printDetails(std::ostream& os) const {
    os << "Type: network | Bandwidth: " << bandwidthBytesPerSecond << " bytes/s\n";
}
