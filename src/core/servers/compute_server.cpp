#include "core/servers/ComputeServer.h"

ComputeServer::ComputeServer(int id, double processingSpeed, int waitingQueueLimit, int capacity)
    : Server(id, processingSpeed, waitingQueueLimit, capacity) {}

ComputeServer::ComputeServer(const ComputeServer& other)
    : Server(other) {}

double ComputeServer::calculateProcessingTime(const Request& request) const {
    return request.getWorkUnit() / getProcessingSpeed();
}

std::unique_ptr<Server> ComputeServer::clone() const {
    return std::make_unique<ComputeServer>(*this);
}

void ComputeServer::printDetails(std::ostream& os) const {
    os << "Type: compute\n";
}
