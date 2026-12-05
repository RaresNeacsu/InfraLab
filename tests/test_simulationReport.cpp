#include "errors/ConfigurationError.h"
#include "errors/ReportError.h"
#undef NDEBUG
#include <cassert>
#include <array>
#include <limits>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "reports/SimulationReport.h"
#include "errors/RequestStateError.h"

void testSimulationReport()
{
    // Validate snapshots at their construction boundary, not only in a report.
    const std::array invalidStatistics{
        std::array{0, 0, 0, 0, 0},
        std::array{-1, 0, 0, 0, 0},
        std::array{1, -1, 0, 0, 0},
        std::array{1, 0, -1, 0, 0},
        std::array{1, 0, 0, -1, 0},
        std::array{1, 0, 0, 0, -1},
        std::array{1, 2, 0, 1, 0},
        std::array{1, 1, 1, 1, 0},
        std::array{1, 0, 2, 1, 0},
        std::array{1, 0, 1, 2, 2},
        std::array{1, std::numeric_limits<int>::max(), 1, std::numeric_limits<int>::max(), 0}
    };
    for (const auto& values : invalidStatistics) {
        bool rejectedStatistics = false;
        try {
            const ServerStats invalid(values[0], values[1], values[2], values[3], values[4]);
        } catch (const ConfigurationError&) {
            rejectedStatistics = true;
        }
        assert(rejectedStatistics);
    }
    const ServerStats idleStatistics(1, 0, 0, 0, 0);
    assert(idleStatistics.getTotalRequestsCount() == 0);
    assert(idleStatistics.getCompletionRate() == 0.0);
    assert(idleStatistics.getRejectionRate() == 0.0);
    assert(idleStatistics.getUnprocessedRate() == 0.0);
    const ServerStats unfinishedStatistics(1, 2, 1, 5, 3);
    assert(std::abs(unfinishedStatistics.getCompletionRate() - 0.4) < 1e-12);
    assert(std::abs(unfinishedStatistics.getRejectionRate() - 0.2) < 1e-12);
    assert(std::abs(unfinishedStatistics.getUnprocessedRate() - 0.4) < 1e-12);
    assert(std::abs(unfinishedStatistics.getCompletionRate() +
        unfinishedStatistics.getRejectionRate() + unfinishedStatistics.getUnprocessedRate() - 1.0) < 1e-12);
    const ServerStats allRejected(2, 0, 3, 3, 0);
    assert(allRejected.getRejectionRate() == 1.0);
    assert(allRejected.getCompletionRate() == 0.0);
    assert(allRejected.getUnprocessedRate() == 0.0);
    const ServerStats allUnfinished(3, 0, 0, 3, 2);
    assert(allUnfinished.getUnprocessedRate() == 1.0);
    const ServerStats allCompleted(4, 3, 0, 3, 1);
    assert(allCompleted.getCompletionRate() == 1.0);
    std::ostringstream percentages;
    percentages << unfinishedStatistics;
    assert(percentages.str().find("Completed=40%, Rejected=20%, Unfinished=40%")
           != std::string::npos);
    assert(unfinishedStatistics.getTotalRequestsCount() -
           unfinishedStatistics.getCompletedRequestsCount() -
           unfinishedStatistics.getRejectedRequestsCount() == 2);
    const ServerStats boundaryStatistics(1, std::numeric_limits<int>::max(),
        0, std::numeric_limits<int>::max(), std::numeric_limits<int>::max());
    assert(boundaryStatistics.getCompletedRequestsCount() == std::numeric_limits<int>::max());
    const SimulationReport statisticsReport({}, {}, {idleStatistics});
    std::ostringstream statisticsExplanation;
    statisticsExplanation << statisticsReport;
    assert(statisticsExplanation.str().find("Global rejections are not attributed to a server.")
           != std::string::npos);

    // test constructor and getters ///////////////////////////////////////////
    Request pending(1, 0.0f, 1);
    Request started(2, 0.0f, 1);
    started.start(0.0f);
    Request first(3, 1.0f, 4);
    first.start(1.5f);
    first.complete(3.5f); // waiting 0.5, response 2.5
    Request second(4, 2.0f, 1);
    second.start(2.0f);
    second.complete(2.25f); // waiting 0, response 0.25
    Request third(5, 1.0f, 2);
    third.start(2.5f);
    third.complete(4.0f); // waiting 1.5, response 3
    Request rejected(6, 1.0f, 1);
    rejected.reject();
    Request otherRejected(7, 2.0f, 2);
    otherRejected.reject();

    const std::vector<Request> noRequests;
    const std::vector<Request> completedRequests{first, second, third};
    const std::vector<Request> rejectedRequests{rejected, otherRejected};
    const SimulationReport empty(noRequests, noRequests);
    const SimulationReport completedOnly(completedRequests, noRequests);
    const SimulationReport rejectedOnly(noRequests, rejectedRequests);
    const SimulationReport mixed(completedRequests, rejectedRequests);
    assert(empty.getCompletedRequestsCount() == 0);
    assert(empty.getRejectedRequestsCount() == 0);
    assert(completedOnly.getCompletedRequestsCount() == 3);
    assert(completedOnly.getRejectedRequestsCount() == 0);
    assert(rejectedOnly.getCompletedRequestsCount() == 0);
    assert(rejectedOnly.getRejectedRequestsCount() == 2);
    assert(mixed.getCompletedRequestsCount() == 3);
    assert(mixed.getRejectedRequestsCount() == 2);

    // test constructor - invalid request states ///////////////////////////////////////////
    bool caught = false;
    caught = false;
    try
    {
        const SimulationReport invalid(std::vector<Request>{first, pending}, rejectedRequests);
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected pending Request in completed input to throw");

    caught = false;
    try
    {
        const SimulationReport invalid(std::vector<Request>{first, started}, rejectedRequests);
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected started Request in completed input to throw");

    caught = false;
    try
    {
        const SimulationReport invalid(std::vector<Request>{first, rejected}, rejectedRequests);
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected rejected Request in completed input to throw");

    caught = false;
    try
    {
        const SimulationReport invalid(completedRequests, std::vector<Request>{rejected, pending});
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected pending Request in rejected input to throw");

    caught = false;
    try
    {
        const SimulationReport invalid(completedRequests, std::vector<Request>{rejected, started});
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected started Request in rejected input to throw");

    caught = false;
    try
    {
        const SimulationReport invalid(completedRequests, std::vector<Request>{rejected, first});
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected completed Request in rejected input to throw");

    // test averageWaitingTime() ///////////////////////////////////////////
    const SimulationReport single(std::vector<Request>{first}, noRequests);
    assert(single.averageWaitingTime() == 0.5f);
    const SimulationReport zeroWaiting(std::vector<Request>{second}, noRequests);
    assert(zeroWaiting.averageWaitingTime() == 0.0f);
    const float tolerance = 0.00001f;
    assert(std::fabs(mixed.averageWaitingTime() - 2.0f / 3.0f) < tolerance);
    assert(std::fabs(completedOnly.averageWaitingTime() - mixed.averageWaitingTime()) < tolerance &&
           "Rejected Requests must not affect waiting time averages");
    assert(std::fabs(mixed.averageWaitingTime() - 2.0f / 3.0f) < tolerance &&
           "Repeated calls must preserve the result");

    // test averageResponseTime() ///////////////////////////////////////////
    assert(single.averageResponseTime() == 2.5f);
    assert(zeroWaiting.averageResponseTime() == 0.25f);
    // (2.5 + 0.25 + 3) / 3 = 5.75/3.
    assert(std::fabs(mixed.averageResponseTime() - 5.75f / 3.0f) < tolerance);
    assert(std::fabs(completedOnly.averageResponseTime() - mixed.averageResponseTime()) < tolerance &&
           "Rejected Requests must not affect response time averages");
    assert(std::fabs(mixed.averageResponseTime() - 5.75f / 3.0f) < tolerance);

    // test average methods - no completed requests ///////////////////////////////////////////
    caught = false;
    try
    {
        empty.averageWaitingTime();
    }
    catch (const ReportError &)
    {
        caught = true;
    }
    assert(caught && "Expected waiting average of empty report to throw");

    caught = false;
    try
    {
        empty.averageResponseTime();
    }
    catch (const ReportError &)
    {
        caught = true;
    }
    assert(caught && "Expected response average of empty report to throw");

    assert(empty.getCompletedRequestsCount() == 0);

    caught = false;
    try
    {
        rejectedOnly.averageWaitingTime();
    }
    catch (const ReportError &)
    {
        caught = true;
    }
    assert(caught && "Expected waiting average of rejected-only report to throw");

    caught = false;
    try
    {
        rejectedOnly.averageResponseTime();
    }
    catch (const ReportError &)
    {
        caught = true;
    }
    assert(caught && "Expected response average of rejected-only report to throw");

    assert(rejectedOnly.getCompletedRequestsCount() == 0);

    // test constructor - independent ownership of input data ///////////////////////////////////////////
    std::vector<Request> sourceCompleted{first};
    std::vector<Request> sourceRejected{rejected};
    const SimulationReport snapshot(sourceCompleted, sourceRejected);
    sourceCompleted[0] = second;
    sourceRejected.clear();
    sourceCompleted.clear();
    assert(snapshot.getCompletedRequestsCount() == 1);
    assert(snapshot.getRejectedRequestsCount() == 1);
    assert(snapshot.averageWaitingTime() == 0.5f);
    assert(snapshot.averageResponseTime() == 2.5f);
    const SimulationReport fromTemporaries(std::vector<Request>{second}, std::vector<Request>{rejected});
    assert(fromTemporaries.averageResponseTime() == 0.25f);

    // test operator<< - empty and rejected-only reports ///////////////////////////////////////////
    std::ostringstream emptyOutput;
    std::ostream& returnedStream = (emptyOutput << empty);
    assert(&returnedStream == &emptyOutput);
    const std::string emptyText =
        "SIMULATION REPORT\n=================\n\nCompleted Requests: 0\n\nRejected Requests: 0\n\n"
        "No completed requests to calculate average times.\nResponse p50: N/A, p95: N/A\nRejected attempts: 0\n";
    assert(emptyOutput.str() == emptyText);
    returnedStream << "end";
    assert(emptyOutput.str() == emptyText + "end");
    std::ostringstream rejectedOutput;
    rejectedOutput << rejectedOnly;
    std::ostringstream expectedRejected;
    expectedRejected << "SIMULATION REPORT\n=================\n\nCompleted Requests: 0\n\nRejected Requests: 2\n"
                     << "  " << rejected << "\n  " << otherRejected << "\n\n"
                     << "No completed requests to calculate average times.\nResponse p50: N/A, p95: N/A\nRejected attempts: 2\n";
    assert(rejectedOutput.str() == expectedRejected.str());

    // test operator<< - completed and mixed reports ///////////////////////////////////////////
    const SimulationReport printable(std::vector<Request>{first, second}, rejectedRequests);
    std::ostringstream output;
    output << printable;
    std::ostringstream expected;
    expected << "SIMULATION REPORT\n=================\n\nCompleted Requests: 2\n"
             << "  " << first << "\n  " << second << "\n\nRejected Requests: 2\n"
             << "  " << rejected << "\n  " << otherRejected << "\n\n"
             << "Average Waiting Time: 0.25 s\nAverage Response Time: 1.375 s\nResponse p50: 0.25 s, p95: 2.5 s\nRejected attempts: 2\n";
    assert(output.str() == expected.str() && "Output must list each Request in input order with correct averages");
    const SimulationReport printableCompleted(std::vector<Request>{first}, noRequests);
    std::ostringstream completedOutput;
    completedOutput << printableCompleted;
    std::ostringstream expectedCompleted;
    expectedCompleted << "SIMULATION REPORT\n=================\n\nCompleted Requests: 1\n  " << first
                      << "\n\nRejected Requests: 0\n\nAverage Waiting Time: 0.5 s\nAverage Response Time: 2.5 s\nResponse p50: 2.5 s, p95: 2.5 s\nRejected attempts: 0\n";
    assert(completedOutput.str() == expectedCompleted.str());
    std::ostringstream repeatedOutput;
    repeatedOutput << printable;
    assert(repeatedOutput.str() == output.str() && "Displaying the report must not consume its data");
    assert(printable.getCompletedRequestsCount() == 2);
    assert(printable.getRejectedRequestsCount() == 2);
    assert(printable.averageWaitingTime() == 0.25f);
    assert(printable.averageResponseTime() == 1.375f);
    std::ostringstream chainedOutput;
    chainedOutput << empty << printable;
    assert(chainedOutput.str() == emptyText + output.str());

    // test getCompletedRequests() and getRejectedRequests() ///////////////////////////////////////////
    assert(empty.getCompletedRequests().empty());
    assert(empty.getRejectedRequests().empty());
    const std::vector<Request>& completedView = mixed.getCompletedRequests();
    const std::vector<Request>& rejectedView = mixed.getRejectedRequests();
    assert(completedView.size() == 3);
    assert(completedView[0].getId() == first.getId());
    assert(completedView[1].getId() == second.getId());
    assert(completedView[2].getId() == third.getId());
    assert(completedView[0].getState() == Request::State::COMPLETED);
    assert(completedView[0].waitingTime() == 0.5f);
    assert(completedView[0].responseTime() == 2.5f);
    assert(rejectedView.size() == 2);
    assert(rejectedView[0].getId() == rejected.getId());
    assert(rejectedView[1].getId() == otherRejected.getId());
    assert(rejectedView[0].getState() == Request::State::REJECTED);
    assert(rejectedView[1].getState() == Request::State::REJECTED);
    assert(snapshot.getCompletedRequests()[0].getId() == first.getId());
    assert(snapshot.getRejectedRequests()[0].getId() == rejected.getId());

    // test fractional workUnit - report preserves request data ///////////////////////////////////////////
    Request fractionalCompleted(100, 0.0f, 1.5f);
    fractionalCompleted.start(0.25f);
    fractionalCompleted.complete(1.0f);
    Request fractionalRejected(101, 0.0f, 0.5f);
    fractionalRejected.reject();
    const SimulationReport fractionalReport(
        std::vector<Request>{fractionalCompleted}, std::vector<Request>{fractionalRejected});
    assert(fractionalReport.getCompletedRequests()[0].getWorkUnit() == 1.5f);
    assert(fractionalReport.getRejectedRequests()[0].getWorkUnit() == 0.5f);
    assert(fractionalReport.averageWaitingTime() == 0.25f);
    assert(fractionalReport.averageResponseTime() == 1.0f);

    const auto renderStatistics = [](const ServerStats& stats) {
        std::ostringstream output;
        output << stats;
        return output.str();
    };
    const std::string unavailableTimes =
        "Average waiting=N/A, Max waiting=N/A, Average response=N/A, Max response=N/A";
    ServerStats timingStatistics(200, 2, 0, 2, 1);
    assert(renderStatistics(timingStatistics).find(unavailableTimes) != std::string::npos);

    Request shortTimed(200, 0.0f, 1.0f);
    shortTimed.start(0.25f);
    shortTimed.complete(1.0f);
    Request longTimed(201, 0.0f, 1.0f);
    longTimed.start(0.75f);
    longTimed.complete(2.0f);
    const std::vector<Request> timingRequests{shortTimed, longTimed};
    timingStatistics.calculateTimeStatistics(timingRequests);
    const std::string timingText = renderStatistics(timingStatistics);
    assert(timingText.find(
        "Average waiting=0.5 s, Max waiting=0.75 s, Average response=1.5 s, Max response=2 s")
        != std::string::npos);
    assert(timingRequests[0].waitingTime() == 0.25f);
    assert(timingRequests[1].responseTime() == 2.0f);
    timingStatistics.calculateTimeStatistics(timingRequests);
    assert(renderStatistics(timingStatistics) == timingText);

    Request quickTimed(202, 0.0f, 0.25f);
    quickTimed.start(0.0f);
    quickTimed.complete(0.25f);
    const std::vector<Request> quickRequests{quickTimed, quickTimed};
    timingStatistics.calculateTimeStatistics(quickRequests);
    assert(renderStatistics(timingStatistics).find(
        "Average waiting=0 s, Max waiting=0 s, Average response=0.25 s, Max response=0.25 s")
        != std::string::npos);
    bool emptySampleRejected = false;
    try {
        timingStatistics.calculateTimeStatistics({});
    } catch (const ConfigurationError&) {
        emptySampleRejected = true;
    }
    assert(emptySampleRejected);
    assert(renderStatistics(timingStatistics).find(unavailableTimes) == std::string::npos);
    ServerStats emptyTiming(203, 0, 0, 0, 0);
    emptyTiming.calculateTimeStatistics({});
    assert(renderStatistics(emptyTiming).find(unavailableTimes) != std::string::npos);
    timingStatistics.calculateTimeStatistics(timingRequests);
    assert(renderStatistics(timingStatistics) == timingText);

    for (const Request& invalidRequest : {pending, started, rejected}) {
        bool invalidTimingCaught = false;
        try {
            timingStatistics.calculateTimeStatistics({shortTimed, invalidRequest});
        } catch (const RequestStateError&) {
            invalidTimingCaught = true;
        }
        assert(invalidTimingCaught);
        assert(renderStatistics(timingStatistics) == timingText);
    }
    ServerStats singleTiming(201, 1, 0, 1, 0);
    singleTiming.calculateTimeStatistics({shortTimed});
    assert(renderStatistics(singleTiming).find(
        "Average waiting=0.25 s, Max waiting=0.25 s, Average response=1 s, Max response=1 s")
        != std::string::npos);
    bool sampleCountRejected = false;
    try {
        ServerStats noCompletions(300, 0, 0, 0, 0);
        noCompletions.calculateTimeStatistics({shortTimed});
    } catch (const ConfigurationError&) {
        sampleCountRejected = true;
    }
    assert(sampleCountRejected);
    for (const auto& reportStats : std::vector<std::vector<ServerStats>>{
        {ServerStats(301, 1, 0, 1, 0)},
        {ServerStats(301, 0, 0, 0, 0), ServerStats(301, 0, 0, 0, 0)}
    }) {
        bool inconsistentReportRejected = false;
        try {
            const SimulationReport inconsistent({}, {}, reportStats);
        } catch (const ConfigurationError&) {
            inconsistentReportRejected = true;
        }
        assert(inconsistentReportRejected);
    }
    bool uncoveredResultsRejected = false;
    try {
        const SimulationReport uncovered({shortTimed}, {}, {ServerStats(302, 0, 0, 0, 0)});
    } catch (const ConfigurationError&) {
        uncoveredResultsRejected = true;
    }
    assert(uncoveredResultsRejected);
    const SimulationReport consistent({shortTimed}, {}, {ServerStats(302, 1, 0, 1, 0)});
    assert(consistent.getCompletedRequestsCount() == 1);

    Request hugeFirst(303, 0.0, 1e308);
    hugeFirst.start(0.0);
    hugeFirst.complete(1e308);
    Request hugeSecond(304, 0.0, 1e308);
    hugeSecond.start(0.0);
    hugeSecond.complete(1e308);
    const SimulationReport hugeReport({hugeFirst, hugeSecond}, {});
    assert(std::isfinite(hugeReport.averageResponseTime()));
    assert(hugeReport.averageResponseTime() == 1e308);

    assert(!idleStatistics.hasTimeStatistics());
    bool unavailableAverageCaught = false;
    try {
        idleStatistics.getAverageWaitingTime();
    } catch (const ReportError&) {
        unavailableAverageCaught = true;
    }
    assert(unavailableAverageCaught);
    assert(singleTiming.hasTimeStatistics());
    assert(singleTiming.getAverageWaitingTime() == 0.25);

    const auto renderReport = [](const SimulationReport& report) {
        std::ostringstream stream;
        stream << report;
        return stream.str();
    };
    const std::string analysisLabel = "Highest average waiting time (completed requests only): ";
    assert(renderReport(statisticsReport).find(analysisLabel + "N/A") != std::string::npos);
    assert(renderReport(consistent).find(analysisLabel + "N/A") != std::string::npos);

    ServerStats lowWait(20, 1, 0, 1, 0);
    lowWait.calculateTimeStatistics({shortTimed});
    ServerStats highWait(30, 1, 0, 1, 0);
    highWait.calculateTimeStatistics({longTimed});
    const SimulationReport differentWaits({shortTimed, longTimed}, {},
        {highWait, idleStatistics, lowWait});
    assert(renderReport(differentWaits).find(analysisLabel + "Server 30, 0.75 s")
           != std::string::npos);

    ServerStats tiedWait(10, 1, 0, 1, 0);
    tiedWait.calculateTimeStatistics({shortTimed});
    for (const auto& order : std::vector<std::vector<ServerStats>>{
        {lowWait, tiedWait}, {tiedWait, lowWait}
    }) {
        const SimulationReport tied({shortTimed, fractionalCompleted}, {}, order);
        assert(renderReport(tied).find(analysisLabel + "Server 10, 0.25 s")
               != std::string::npos);
    }

    ServerStats zeroWait(40, 1, 0, 1, 0);
    zeroWait.calculateTimeStatistics({quickTimed});
    const SimulationReport zeroWaitReport({quickTimed}, {}, {idleStatistics, zeroWait});
    assert(renderReport(zeroWaitReport).find(analysisLabel + "Server 40, 0 s")
           != std::string::npos);

    const std::string queueLabel = "Largest observed waiting queue: ";
    assert(renderReport(statisticsReport).find(queueLabel + "No waiting queues formed.")
           != std::string::npos);
    assert(renderReport(zeroWaitReport).find(queueLabel + "No waiting queues formed.")
           != std::string::npos);
    const ServerStats smallQueue(5, 0, 0, 3, 1);
    const ServerStats largeQueue(20, 0, 0, 4, 3);
    const ServerStats tiedQueue(10, 0, 0, 4, 3);
    const SimulationReport queueReport({}, {}, {smallQueue, largeQueue, idleStatistics});
    assert(renderReport(queueReport).find(queueLabel + "Server 20, 3 requests")
           != std::string::npos);
    for (const auto& order : std::vector<std::vector<ServerStats>>{
        {largeQueue, smallQueue, tiedQueue}, {tiedQueue, smallQueue, largeQueue}
    }) {
        const SimulationReport tiedQueues({}, {}, order);
        assert(renderReport(tiedQueues).find(queueLabel + "Server 10, 3 requests")
               != std::string::npos);
    }
}
