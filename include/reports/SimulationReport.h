#ifndef SIMULATION_REPORT_H
#define SIMULATION_REPORT_H
#include <array>
#include <optional>
#include <ostream>
#include <vector>
#include "core/Request.h"
#include "reports/ServerStats.h"

class SimulationReport
{
    public:
        SimulationReport(const std::vector<Request>& completedRequests, const std::vector<Request>& rejectedRequests, const std::vector<ServerStats>& serverReports = {},
                         std::size_t retriedRejections = 0);
        double averageWaitingTime() const;
        double averageResponseTime() const;
        std::optional<std::array<double, 2>> responsePercentiles() const;
        void writeResponsePercentiles(std::ostream& os) const;
        std::size_t rejectedAttemptCount() const;
        int getCompletedRequestsCount() const { return completedRequests.size(); }
        int getRejectedRequestsCount() const { return rejectedRequests.size(); }
        const std::vector<Request>& getCompletedRequests() const { return completedRequests; }
        const std::vector<Request>& getRejectedRequests() const { return rejectedRequests; }
        const std::vector<ServerStats>& getServerReports() const { return serverReports; }
        friend std::ostream& operator<<(std::ostream& os, const SimulationReport& report);
    private:
        void writeWaitingTimeAnalysis(std::ostream& os) const;
        void writeQueueAnalysis(std::ostream& os) const;
        std::vector<Request> completedRequests;
        std::vector<Request> rejectedRequests;
        std::vector<ServerStats> serverReports;
        std::vector<double> responseTimes;
        std::size_t retriedRejections;
};

#endif // SIMULATION_REPORT_H
