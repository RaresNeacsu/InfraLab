#include "errors/ReportError.h"
#include "errors/ConfigurationError.h"
#include "reports/SimulationReport.h"
#include <algorithm>
#include <stdexcept>
#include <unordered_set>

SimulationReport::SimulationReport(const std::vector<Request> &completedRequests, const std::vector<Request> &rejectedRequests, const std::vector<ServerStats> &serverReports, std::size_t retriedRejections)
    : completedRequests(completedRequests), rejectedRequests(rejectedRequests),
      serverReports(serverReports), retriedRejections(retriedRejections)
{
    std::unordered_set<int> requestIds;
    for (const auto &request : completedRequests)
    {
        if (request.getState() != Request::State::COMPLETED || !requestIds.insert(request.getId()).second)
        {
            throw ConfigurationError("All requests in completedRequests must be in COMPLETED state.");
        }
    }
    responseTimes.reserve(completedRequests.size());
    for (const auto& request : completedRequests)
    {
        responseTimes.push_back(request.responseTime());
    }
    std::sort(responseTimes.begin(), responseTimes.end());
    for (const auto &request : rejectedRequests)
    {
        if (request.getState() != Request::State::REJECTED || !requestIds.insert(request.getId()).second)
        {
            throw ConfigurationError("All requests in rejectedRequests must be in REJECTED state.");
        }
    }
    if (!serverReports.empty()) {
        std::unordered_set<int> serverIds;
        std::size_t remainingCompleted = completedRequests.size();
        std::size_t remainingRejected = rejectedRequests.size();
        for (const auto& stats : serverReports) {
            const auto completed = static_cast<std::size_t>(stats.getCompletedRequestsCount());
            const auto rejected = static_cast<std::size_t>(stats.getRejectedRequestsCount());
            if (!serverIds.insert(stats.getId()).second ||
                completed > remainingCompleted || rejected > remainingRejected) {
                throw ConfigurationError("Server statistics do not match report results.");
            }
            remainingCompleted -= completed;
            remainingRejected -= rejected;
        }
        if (remainingCompleted != 0) {
            throw ConfigurationError("Server statistics do not cover every report result.");
        }
    }

};

double SimulationReport::averageWaitingTime() const
{
    if (completedRequests.empty())
    {
        throw ReportError("No completed requests to calculate average waiting time.");
    }
    double totalWaitingTime = 0.0f;
    for (const auto &request : completedRequests)
    {
        totalWaitingTime += request.waitingTime() / completedRequests.size();
    }
    return totalWaitingTime;
}

double SimulationReport::averageResponseTime() const
{
    if (completedRequests.empty())
    {
        throw ReportError("No completed requests to calculate average response time.");
    }
    double totalResponseTime = 0.0f;
    for (const auto &request : completedRequests)
    {
        totalResponseTime += request.responseTime() / completedRequests.size();
    }
    return totalResponseTime;
}

void SimulationReport::writeWaitingTimeAnalysis(std::ostream& os) const
{
    const ServerStats* selected = nullptr;
    for (const auto& stats : serverReports)
    {
        if (!stats.hasTimeStatistics()) continue;
        if (selected == nullptr || stats.getAverageWaitingTime() > selected->getAverageWaitingTime() ||
            (stats.getAverageWaitingTime() == selected->getAverageWaitingTime() && stats.getId() < selected->getId()))
        {
            selected = &stats;
        }
    }
    os << "Highest average waiting time (completed requests only): ";
    if (selected == nullptr)
    {
        os << "N/A - no server has timing statistics.\n";
    }
    else
    {
        os << "Server " << selected->getId() << ", "
           << selected->getAverageWaitingTime() << " s\n";
    }
}

void SimulationReport::writeQueueAnalysis(std::ostream& os) const
{
    const ServerStats* selected = nullptr;
    for (const auto& stats : serverReports)
    {
        if (stats.getMaxWaitingQueueSize() == 0) continue;
        if (selected == nullptr || stats.getMaxWaitingQueueSize() > selected->getMaxWaitingQueueSize() ||
            (stats.getMaxWaitingQueueSize() == selected->getMaxWaitingQueueSize() && stats.getId() < selected->getId()))
        {
            selected = &stats;
        }
    }
    os << "Largest observed waiting queue: ";
    if (selected == nullptr)
    {
        os << "No waiting queues formed.\n";
    }
    else
    {
        os << "Server " << selected->getId() << ", "
           << selected->getMaxWaitingQueueSize() << " requests\n";
    }
}

std::size_t SimulationReport::rejectedAttemptCount() const
{
    return rejectedRequests.size() + retriedRejections;
}

std::optional<std::array<double, 2>> SimulationReport::responsePercentiles() const
{
    if (responseTimes.empty())
    {
        return std::nullopt;
    }
    const auto lastIndex = responseTimes.size() - 1;
    return std::array{responseTimes[lastIndex / 2], responseTimes[lastIndex - responseTimes.size() / 20]};
}

void SimulationReport::writeResponsePercentiles(std::ostream& os) const
{
    if (const auto percentiles = responsePercentiles())
    {
        os << "Response p50: " << (*percentiles)[0] << " s, p95: " << (*percentiles)[1] << " s\n";
    }
    else
    {
        os << "Response p50: N/A, p95: N/A\n";
    }
}

std::ostream &operator<<(std::ostream &os, const SimulationReport &report)
{
    os << "SIMULATION REPORT\n=================\n\n";
    os << "Completed Requests: " << report.getCompletedRequestsCount() << "\n";
    for (const auto &request : report.completedRequests)
    {
        os << "  " << request << "\n";
    }
    os << "\n";
    os << "Rejected Requests: " << report.getRejectedRequestsCount() << "\n";
    for (const auto &request : report.rejectedRequests)
    {
        os << "  " << request << "\n";
    }
    os << "\n";
    if (report.getCompletedRequestsCount() > 0)
    {
        os << "Average Waiting Time: " << report.averageWaitingTime() << " s\n";
        os << "Average Response Time: " << report.averageResponseTime() << " s\n";
    }
    else
    {
        os << "No completed requests to calculate average times.\n";
    }
    report.writeResponsePercentiles(os);
    os << "Rejected attempts: " << report.rejectedAttemptCount() << '\n';
    if (!report.serverReports.empty())
    {
        os << "\nServer Statistics:\n";
        for (const auto& stats : report.serverReports)
        {
            os << "  " << stats << '\n';
        }
        os << "Global rejections are not attributed to a server.\n";
        report.writeWaitingTimeAnalysis(os);
        report.writeQueueAnalysis(os);
    }
    return os;
}
