#include "errors/ConfigurationError.h"
#include "core/Simulation.h"
#include "core/servers/Server.h"
#include "core/servers/NetworkServer.h"
#include "reports/SimulationReport.h"
#include "reports/ServerStats.h"
#include <algorithm>
#include <stdexcept>
#include <cmath>
#include <limits>
#include <utility>
#include <unordered_set>

Simulation::Simulation(const std::vector<std::unique_ptr<Server>> &servers, const std::vector<Request> &incomingRequests, double maximumTime, std::unique_ptr<RoutingStrategy> strategy, bool retryEnabled)
    : incomingRequests(incomingRequests), maximumTime(maximumTime),
      retryEnabled(retryEnabled), routingStrategy(std::move(strategy))
{
    if (servers.empty())
    {
        throw ConfigurationError("Servers vector cannot be empty");
    }
    if (!this->routingStrategy)
    {
        throw ConfigurationError("Routing strategy cannot be null");
    }
    std::unordered_set<int> serverIds;
    for (const auto& server : servers) {
        if (!server) {
            throw ConfigurationError("Server cannot be null.");
        }
        if (!serverIds.insert(server->getId()).second) {
            throw ConfigurationError("Server IDs must be unique.");
        }
    }
    this->servers.reserve(servers.size());
    for (const auto& server : servers) {
        this->servers.push_back(server->clone());
    }
    std::unordered_set<int> requestIds;
    for (std::size_t i = 0; i < incomingRequests.size(); ++i) {
        const auto& request = incomingRequests[i];
        if (request.getState() != Request::State::PENDING ||
            !requestIds.insert(request.getId()).second) {
            throw ConfigurationError("Incoming requests must be pending and have unique IDs.");
        }
        if (i > 0 && request.getArrivalTime() < incomingRequests[i - 1].getArrivalTime()) {
            throw ConfigurationError("Incoming requests must be ordered by arrival time.");
        }
    }
    if (maximumTime <= 0.0f || std::isnan(maximumTime) || std::isinf(maximumTime))
    {
        throw ConfigurationError("Maximum time must be a valid positive double");
    }

}

Simulation::Simulation(const Simulation& other)
    : incomingRequests(other.incomingRequests),
      globallyRejectedRequests(other.globallyRejectedRequests), pendingRetries(other.pendingRetries),
      retriedRejections(other.retriedRejections), nextArrivalIndex(other.nextArrivalIndex),
      currentTime(other.currentTime), maximumTime(other.maximumTime), retryEnabled(other.retryEnabled),
      routingStrategy(other.routingStrategy->clone())
{
    servers.reserve(other.servers.size());
    for (const auto& server : other.servers) {
        servers.push_back(server->clone());
    }
}

void Simulation::swap(Simulation& other) noexcept
{
    using std::swap;
    swap(servers, other.servers);
    swap(incomingRequests, other.incomingRequests);
    swap(globallyRejectedRequests, other.globallyRejectedRequests);
    swap(pendingRetries, other.pendingRetries);
    swap(retriedRejections, other.retriedRejections);
    swap(nextArrivalIndex, other.nextArrivalIndex);
    swap(currentTime, other.currentTime);
    swap(maximumTime, other.maximumTime);
    swap(retryEnabled, other.retryEnabled);
    swap(routingStrategy, other.routingStrategy);
}

Simulation& Simulation::operator=(const Simulation& other)
{
    Simulation copy(other);
    swap(copy);
    return *this;
}

double Simulation::nextEventTime() const
{
    double earliestEventTime = std::numeric_limits<double>::infinity();
    if (nextArrivalIndex < incomingRequests.size())
    {
        earliestEventTime = incomingRequests[nextArrivalIndex].getArrivalTime();
    }
    if (!pendingRetries.empty())
    {
        earliestEventTime = std::min(earliestEventTime, pendingRetries.begin()->first);
    }
    for (const auto &server : servers)
    {
        double serverNextCompletionTime = server->nextCompletionTime();
        if (serverNextCompletionTime < earliestEventTime)
        {
            earliestEventTime = serverNextCompletionTime;
        }
    }
    return earliestEventTime;
}

Simulation::StepResult Simulation::step()
{
    double nextTime = nextEventTime();
    if (nextTime == std::numeric_limits<double>::infinity())
    {
        return StepResult::Completed;
    }
    if (nextTime > maximumTime)
    {
        currentTime = maximumTime;
        return StepResult::TimeLimitReached;
    }
    currentTime = nextTime;
    for(auto& server : servers)
    {
        server->completeActiveRequest(currentTime);
    }
    for (auto& server : servers)
    {
        server->waitingQueueToActive(currentTime);
    }
    while (nextArrivalIndex < incomingRequests.size() && incomingRequests[nextArrivalIndex].getArrivalTime() <= currentTime)
    {
        routeAttempt({nextArrivalIndex, incomingRequests[nextArrivalIndex].maxRetries});
        ++nextArrivalIndex;
    }
    while (!pendingRetries.empty() && pendingRetries.begin()->first <= currentTime)
    {
        const auto retry = pendingRetries.begin();
        routeAttempt(retry->second);
        pendingRetries.erase(retry);
    }
    return StepResult::EventProcessed;

}

void Simulation::routeAttempt(Attempt attempt)
{
    const auto& request = incomingRequests[attempt.requestIndex];
    const auto selectedServer = routingStrategy->chooseServer(servers);
    if (selectedServer)
    {
        Request accepted = request;
        accepted.attemptArrivalTime = currentTime;
        servers[*selectedServer]->submitRequest(accepted, currentTime);
        return;
    }
    if (retryEnabled && attempt.retriesRemaining > 0)
    {
        const double retryTime = currentTime + request.retryDelay;
        if (!std::isfinite(retryTime) || retryTime <= currentTime)
        {
            throw ConfigurationError("Retry delay cannot be represented at the current simulation time.");
        }
        pendingRetries.emplace(retryTime, Attempt{attempt.requestIndex, attempt.retriesRemaining - 1});
        ++retriedRejections;
        return;
    }
    Request rejected = request;
    rejected.reject();
    globallyRejectedRequests.push_back(rejected);
}

SimulationReport Simulation::collectReport() const
{
    std::vector<Request> completedRequests;
    std::vector<Request> rejectedRequests = globallyRejectedRequests;
    std::vector<ServerStats> serverReports;
    for (const auto& server : servers)
    {
        std::vector<Request> completedLocalRequests;
        std::vector<Request> rejectedLocalRequests;
        server->collectCompletedRequests(completedLocalRequests);
        server->collectRejectedRequests(rejectedLocalRequests);
        rejectedRequests.insert(rejectedRequests.end(), rejectedLocalRequests.begin(), rejectedLocalRequests.end());
        completedRequests.insert(completedRequests.end(), completedLocalRequests.begin(), completedLocalRequests.end());
        int completedCount = 0;
        int rejectedCount = 0;
        int totalCount = 0;
        int maxQueueSize = 0;
        server->collectServerStatistics(completedCount, rejectedCount, totalCount, maxQueueSize);
        serverReports.emplace_back(server->getId(), completedCount, rejectedCount, totalCount, maxQueueSize);
        serverReports.back().calculateTimeStatistics(completedLocalRequests);
    }
    return SimulationReport(completedRequests, rejectedRequests, serverReports, retriedRejections);
}

std::ostream& operator<<(std::ostream& os, const Simulation& simulation)
{
    os << "Simulation State:\n";
    os << "Current Time: " << simulation.currentTime << "\n";
    os << "Maximum Time: " << simulation.maximumTime << "\n";
    os << "Next Arrival Index: " << simulation.nextArrivalIndex << "\n";
    os << "Routing Strategy: " << *simulation.routingStrategy << "\n";
    os << "Incoming Requests:\n";
    for (const auto& request : simulation.incomingRequests)
    {
        os << "  " << request << "\n";
    }
    os << "\nServers:\n";
    double totalNetworkBandwidth = 0.0;
    for (const auto& server : simulation.servers)
    {
        os << *server << "\n";
        if (const auto* networkServer = dynamic_cast<const NetworkServer*>(server.get()))
        {
            totalNetworkBandwidth += networkServer->getBandwidthBytesPerSecond();
        }
    }
    if (totalNetworkBandwidth > 0.0)
    {
        os << "Total configured network bandwidth: " << totalNetworkBandwidth << " bytes/s\n";
    }
    return os;
}
