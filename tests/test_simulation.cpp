#include "server_fixtures.h"
#include "io/file_loading.h"
#include "errors/ConfigurationError.h"
#include "errors/SimulationTimeError.h"
#include "routing/RoundRobinStrategy.h"
#include "routing/LeastLoadedStrategy.h"
#include "routing/FastestServerStrategy.h"
#include <memory>
#undef NDEBUG
#include <cassert>
#include <limits>
#include <sstream>
#include <string>
#include <stdexcept>
#include <vector>
#include <utility>

#include "core/Simulation.h"

namespace {
void assertCurrentTime(const Simulation& simulation, float expectedTime)
{
    std::ostringstream actual;
    actual << simulation;
    std::ostringstream expected;
    expected << "Current Time: " << expectedTime << "\n";
    assert(actual.str().find(expected.str()) != std::string::npos);
}
} // namespace

void testSimulation()
{
    const std::vector<std::unique_ptr<Server>> servers = makeServers({ComputeServer(1, 2.0f, 2, 1)});
    const std::vector<std::unique_ptr<Server>> noServers;
    const std::vector<Request> noTraffic;
    const std::vector<Request> traffic{Request(1, 1.0f, 2)};
    bool caught = false;

    bool nullStrategyCaught = false;
    try {
        const Simulation noStrategy(servers, noTraffic, 10.0, nullptr);
    } catch (const ConfigurationError&) {
        nullStrategyCaught = true;
    }
    assert(nullStrategyCaught);

    // test constructor - empty servers ///////////////////////////////////////////
    caught = false;
    try
    {
        const Simulation simulation(noServers, noTraffic, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected empty servers to throw with empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(noServers, traffic, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected empty servers to throw with non-empty traffic");

    // test constructor - valid traffic ///////////////////////////////////////////
    caught = false;
    try
    {
        const Simulation simulation(servers, noTraffic, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(!caught && "Expected valid servers and time to accept empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, traffic, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(!caught && "Expected one pending Request to be accepted");

    // test constructor - non-pending requests ///////////////////////////////////////////
    Request started(2, 1.0f, 1);
    started.start(1.0f);
    Request completed = started;
    completed.complete(2.0f);
    Request rejected(3, 1.0f, 1);
    rejected.reject();

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{started}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected started Request alone to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{started, traffic.front()}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected started Request at the first position to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{traffic.front(), started}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected started Request at a later position to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{completed}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected completed Request alone to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{completed, traffic.front()}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected completed Request at the first position to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{traffic.front(), completed}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected completed Request at a later position to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{rejected}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected rejected Request alone to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{rejected, traffic.front()}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected rejected Request at the first position to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{traffic.front(), rejected}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected rejected Request at a later position to throw");

    // test constructor - arrival ordering ///////////////////////////////////////////
    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{Request(4, 2.0f, 1), Request(5, 1.0f, 1)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected decreasing arrivals to throw");

    caught = false;
    try
    {
        const Simulation simulation(servers, std::vector<Request>{Request(4, 0.0f, 1), Request(5, 2.0f, 1), Request(6, 1.0f, 1)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected a later decrease in arrival time to throw");

    const std::vector<Request> orderedTraffic{
        Request(4, 0.0f, 1), Request(5, 1.0f, 1), Request(6, 1.0f, 1), Request(7, 2.0f, 1)
    };
    caught = false;
    try
    {
        const Simulation simulation(servers, orderedTraffic, 10.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(!caught && "Expected ordered traffic with equal arrivals to be accepted");

    // test constructor - invalid maximum time with non-empty traffic ///////////////////////////////////////////
    caught = false;
    try
    {
        const Simulation simulation(servers, traffic, 0.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected zero maximum time to throw with non-empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, traffic, -1.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected negative maximum time to throw with non-empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, traffic, std::numeric_limits<float>::quiet_NaN(), std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected NaN maximum time to throw with non-empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, traffic, std::numeric_limits<float>::infinity(), std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected positive infinite maximum time to throw with non-empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, traffic, -std::numeric_limits<float>::infinity(), std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected negative infinite maximum time to throw with non-empty traffic");

    // test constructor - invalid maximum time with empty traffic ///////////////////////////////////////////
    caught = false;
    try
    {
        const Simulation simulation(servers, noTraffic, 0.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected zero maximum time to throw with empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, noTraffic, -1.0f, std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected negative maximum time to throw with empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, noTraffic, std::numeric_limits<float>::quiet_NaN(), std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected NaN maximum time to throw with empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, noTraffic, std::numeric_limits<float>::infinity(), std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected positive infinite maximum time to throw with empty traffic");

    caught = false;
    try
    {
        const Simulation simulation(servers, noTraffic, -std::numeric_limits<float>::infinity(), std::make_unique<RoundRobinStrategy>());
    }
    catch (const ConfigurationError &)
    {
        caught = true;
    }
    assert(caught && "Expected negative infinite maximum time to throw with empty traffic");


    // test step() - earliest event across servers and independent snapshots ///////////////////////////////////////////
    ComputeServer busy(2, 2.0f, 1, 2);
    bool accepted = busy.submitRequest(Request(15, 0.0f, 8), 0.0f);
    assert(accepted);
    accepted = busy.submitRequest(Request(16, 0.0f, 3), 0.0f);
    assert(accepted);
    ComputeServer faster(3, 4.0f, 0, 1);
    accepted = faster.submitRequest(Request(19, 0.0f, 3), 0.0f);
    assert(accepted);
    const ComputeServer idle(4, 1.0f, 0, 1);
    Simulation snapshots(makeServers({idle, busy, faster}), noTraffic, 20.0f, std::make_unique<RoundRobinStrategy>());
    Simulation reordered(makeServers({faster, busy, idle}), noTraffic, 20.0f, std::make_unique<RoundRobinStrategy>());
    faster.completeActiveRequest(0.75f);
    busy.completeActiveRequest(4.0f);
    Simulation::StepResult snapshotResult = snapshots.step();
    assert(snapshotResult == Simulation::StepResult::EventProcessed);
    assertCurrentTime(snapshots, 0.75f);
    snapshotResult = reordered.step();
    assert(snapshotResult == Simulation::StepResult::EventProcessed);
    assertCurrentTime(reordered, 0.75f);
    const SimulationReport firstSnapshot = snapshots.collectReport();
    assert(firstSnapshot.getCompletedRequestsCount() == 1);
    assert(firstSnapshot.getCompletedRequests().front().getId() == 19);
    snapshotResult = snapshots.step();
    assert(snapshotResult == Simulation::StepResult::EventProcessed);
    assertCurrentTime(snapshots, 1.5f);
    snapshotResult = snapshots.step();
    assert(snapshotResult == Simulation::StepResult::EventProcessed);
    assertCurrentTime(snapshots, 4.0f);
    snapshotResult = snapshots.step();
    assert(snapshotResult == Simulation::StepResult::Completed);
    const SimulationReport remainingSnapshot = snapshots.collectReport();
    assert(remainingSnapshot.getCompletedRequestsCount() == 3);
    assert(firstSnapshot.getCompletedRequestsCount() == 1);
    Simulation finishedServers(makeServers({busy, faster}), noTraffic, 20.0f, std::make_unique<RoundRobinStrategy>());
    snapshotResult = finishedServers.step();
    assert(snapshotResult == Simulation::StepResult::Completed);

    // test step() - no events and repeated completion ///////////////////////////////////////////
    Simulation idleSimulation(servers, noTraffic, 10.0f, std::make_unique<RoundRobinStrategy>());
    Simulation::StepResult result = idleSimulation.step();
    assert(result == Simulation::StepResult::Completed);
    result = idleSimulation.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - arrival at zero and fractional completion ///////////////////////////////////////////
    Simulation singleStep(makeServers({ComputeServer(20, 2.0f, 0, 1)}),
        std::vector<Request>{Request(20, 0.0f, 3)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    result = singleStep.step();
    assertCurrentTime(singleStep, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = singleStep.step();
    assertCurrentTime(singleStep, 1.5f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = singleStep.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - all equal-time arrivals processed together ///////////////////////////////////////////
    Simulation sameTime(makeServers({ComputeServer(21, 1.0f, 0, 2)}),
        std::vector<Request>{Request(21, 1.0f, 2), Request(22, 1.0f, 1)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    result = sameTime.step();
    assertCurrentTime(sameTime, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = sameTime.step();
    assertCurrentTime(sameTime, 2.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = sameTime.step();
    assertCurrentTime(sameTime, 3.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = sameTime.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - completion before arrival at the same time ///////////////////////////////////////////
    Simulation completionBeforeArrival(makeServers({ComputeServer(22, 1.0f, 0, 1)}),
        std::vector<Request>{Request(23, 0.0f, 1), Request(24, 1.0f, 2)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    result = completionBeforeArrival.step();
    assertCurrentTime(completionBeforeArrival, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = completionBeforeArrival.step();
    assertCurrentTime(completionBeforeArrival, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);

    // test step() - waiting requests before new arrivals ///////////////////////////////////////////
    Simulation waitingPriority(makeServers({ComputeServer(23, 1.0f, 1, 1)}),
        std::vector<Request>{Request(25, 0.0f, 1), Request(26, 0.0f, 2), Request(27, 1.0f, 4)}, 20.0f, std::make_unique<RoundRobinStrategy>());
    result = waitingPriority.step();
    assertCurrentTime(waitingPriority, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = waitingPriority.step();
    assertCurrentTime(waitingPriority, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = waitingPriority.step();
    assertCurrentTime(waitingPriority, 3.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = waitingPriority.step();
    assertCurrentTime(waitingPriority, 7.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = waitingPriority.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - round robin persists between steps and wraps ///////////////////////////////////////////
    Simulation roundRobin(makeServers({ComputeServer(24, 1.0f, 0, 2), ComputeServer(25, 2.0f, 0, 2)}),
        std::vector<Request>{Request(28, 0.0f, 4), Request(29, 0.5f, 2), Request(30, 1.0f, 1)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    result = roundRobin.step();
    assertCurrentTime(roundRobin, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = roundRobin.step();
    assertCurrentTime(roundRobin, 0.5f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = roundRobin.step();
    assertCurrentTime(roundRobin, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = roundRobin.step();
    assertCurrentTime(roundRobin, 1.5f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = roundRobin.step();
    assertCurrentTime(roundRobin, 2.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = roundRobin.step();
    assertCurrentTime(roundRobin, 4.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = roundRobin.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - refusal consumes arrival without stopping simulation ///////////////////////////////////////////
    Simulation refusal(makeServers({ComputeServer(26, 1.0f, 0, 1)}),
        std::vector<Request>{Request(31, 0.0f, 3), Request(32, 1.0f, 1)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    result = refusal.step();
    assertCurrentTime(refusal, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = refusal.step();
    assertCurrentTime(refusal, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = refusal.step();
    assertCurrentTime(refusal, 3.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = refusal.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - time limit before arrival or active completion ///////////////////////////////////////////
    Simulation lateArrival(servers, std::vector<Request>{Request(33, 5.0f, 1)}, 4.0f, std::make_unique<RoundRobinStrategy>());
    result = lateArrival.step();
    assertCurrentTime(lateArrival, 4.0f);
    assert(result == Simulation::StepResult::TimeLimitReached);
    result = lateArrival.step();
    assertCurrentTime(lateArrival, 4.0f);
    assert(result == Simulation::StepResult::TimeLimitReached);
    Simulation lateCompletion(makeServers({ComputeServer(27, 1.0f, 0, 1)}),
        std::vector<Request>{Request(34, 0.0f, 5)}, 4.0f, std::make_unique<RoundRobinStrategy>());
    result = lateCompletion.step();
    assertCurrentTime(lateCompletion, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = lateCompletion.step();
    assertCurrentTime(lateCompletion, 4.0f);
    assert(result == Simulation::StepResult::TimeLimitReached);

    // test step() - events exactly at maximum time are processed ///////////////////////////////////////////
    Simulation boundaryArrival(makeServers({ComputeServer(28, 1.0f, 0, 1)}),
        std::vector<Request>{Request(35, 4.0f, 1)}, 4.0f, std::make_unique<RoundRobinStrategy>());
    result = boundaryArrival.step();
    assertCurrentTime(boundaryArrival, 4.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = boundaryArrival.step();
    assertCurrentTime(boundaryArrival, 4.0f);
    assert(result == Simulation::StepResult::TimeLimitReached);
    Simulation boundaryCompletion(makeServers({ComputeServer(29, 1.0f, 0, 1)}),
        std::vector<Request>{Request(36, 0.0f, 4)}, 4.0f, std::make_unique<RoundRobinStrategy>());
    result = boundaryCompletion.step();
    assertCurrentTime(boundaryCompletion, 0.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = boundaryCompletion.step();
    assertCurrentTime(boundaryCompletion, 4.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = boundaryCompletion.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - skip a full server and resume after the accepting server ///////////////////////////////////////////
    ComputeServer occupiedA(40, 1.0f, 0, 1);
    const ComputeServer freeB(41, 1.0f, 0, 1);
    accepted = occupiedA.submitRequest(Request(40, 0.0f, 10), 0.0f);
    assert(accepted); // A remains busy until 10; B starts idle.
    Simulation rejectionRotation(makeServers({occupiedA, freeB}),
        std::vector<Request>{Request(41, 1.0f, 1), Request(42, 3.0f, 1)}, 20.0f, std::make_unique<RoundRobinStrategy>());
    result = rejectionRotation.step(); // Arrival at 1 skips full A and starts on B.
    assertCurrentTime(rejectionRotation, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = rejectionRotation.step(); // Request 41 finishes on B.
    assertCurrentTime(rejectionRotation, 2.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = rejectionRotation.step(); // Arrival at 3 skips full A again.
    assertCurrentTime(rejectionRotation, 3.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = rejectionRotation.step();
    assertCurrentTime(rejectionRotation, 4.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = rejectionRotation.step();
    assertCurrentTime(rejectionRotation, 10.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = rejectionRotation.step();
    assert(result == Simulation::StepResult::Completed);

    // test step() - verify outcomes through reports ///////////////////////////////////////////
    result = completionBeforeArrival.step();
    assert(result == Simulation::StepResult::EventProcessed);
    const SimulationReport priorityReport = completionBeforeArrival.collectReport();
    assert(priorityReport.getCompletedRequestsCount() == 2);
    assert(priorityReport.getRejectedRequestsCount() == 0);
    assert(priorityReport.averageWaitingTime() == 0.0f);
    assert(priorityReport.averageResponseTime() == 1.5f);
    const SimulationReport waitingReport = waitingPriority.collectReport();
    assert(waitingReport.getCompletedRequestsCount() == 3);
    assert(waitingReport.getRejectedRequestsCount() == 0);
    assert(waitingReport.getCompletedRequests()[1].getId() == 26);
    assert(waitingReport.getCompletedRequests()[1].waitingTime() == 1.0f);
    assert(waitingReport.getCompletedRequests()[2].waitingTime() == 2.0f);
    const SimulationReport robinReport = roundRobin.collectReport();
    assert(robinReport.getCompletedRequestsCount() == 3);
    assert(robinReport.getRejectedRequestsCount() == 0);
    assert(robinReport.getCompletedRequests()[0].getId() == 30);
    assert(robinReport.getCompletedRequests()[0].responseTime() == 1.0f);
    assert(robinReport.getCompletedRequests()[2].getId() == 29);
    assert(robinReport.getCompletedRequests()[2].responseTime() == 1.0f);
    const SimulationReport refusedReport = refusal.collectReport();
    assert(refusedReport.getCompletedRequestsCount() == 1);
    assert(refusedReport.getRejectedRequestsCount() == 1);
    assert(refusedReport.getRejectedRequests().front().getId() == 32);
    const SimulationReport lateArrivalReport = lateArrival.collectReport();
    assert(lateArrivalReport.getCompletedRequestsCount() == 0);
    assert(lateArrivalReport.getRejectedRequestsCount() == 0);
    const SimulationReport lateCompletionReport = lateCompletion.collectReport();
    assert(lateCompletionReport.getCompletedRequestsCount() == 0);
    const SimulationReport boundaryReport = boundaryCompletion.collectReport();
    assert(boundaryReport.getCompletedRequestsCount() == 1);
    assert(boundaryReport.averageResponseTime() == 4.0f);

    // test collectReport() - original scenario ///////////////////////////////////////////
    const std::vector<std::unique_ptr<Server>> originalServers = makeServers({
        ComputeServer(50, 2.0f, 2, 1), ComputeServer(51, 2.0f, 2, 1)
    });
    const std::vector<Request> originalTraffic{
        Request(50, 0.0f, 6), Request(51, 0.0f, 6), Request(52, 0.0f, 6)
    };
    Simulation originalScenario(originalServers, originalTraffic, 20.0f, std::make_unique<RoundRobinStrategy>());
    result = originalScenario.step();
    int originalSteps = 1;
    while (result == Simulation::StepResult::EventProcessed && originalSteps < 10)
    {
        result = originalScenario.step();
        ++originalSteps;
    }
    assert(result == Simulation::StepResult::Completed && "Original scenario must finish within the step bound");
    const SimulationReport originalReport = originalScenario.collectReport();
    assert(originalReport.getCompletedRequestsCount() == 3);
    assert(originalReport.getRejectedRequestsCount() == 0);
    assert(originalReport.averageWaitingTime() == 1.0f);
    assert(originalReport.averageResponseTime() == 4.0f);
    assert(originalReport.getCompletedRequests().size() == 3);
    assert(originalReport.getRejectedRequests().empty());
    // ComputeServer A completes requests 50 and 52; B completes request 51.
    // Report order is server collection order, not global completion order.
    const std::vector<Request>& originalCompleted = originalReport.getCompletedRequests();
    assert(originalCompleted[0].getId() == 50);
    assert(originalCompleted[0].waitingTime() == 0.0f);
    assert(originalCompleted[0].responseTime() == 3.0f);
    assert(originalCompleted[1].getId() == 52);
    assert(originalCompleted[1].waitingTime() == 3.0f);
    assert(originalCompleted[1].responseTime() == 6.0f);
    assert(originalCompleted[2].getId() == 51);
    assert(originalCompleted[2].waitingTime() == 0.0f);
    assert(originalCompleted[2].responseTime() == 3.0f);
    std::ostringstream beforeCollection;
    beforeCollection << originalScenario;
    const Simulation& constScenario = originalScenario;
    const SimulationReport drainedReport = constScenario.collectReport();
    std::ostringstream afterCollection;
    afterCollection << originalScenario;
    assert(beforeCollection.str() == afterCollection.str());
    std::ostringstream firstReportText;
    std::ostringstream secondReportText;
    firstReportText << originalReport;
    secondReportText << drainedReport;
    assert(firstReportText.str() == secondReportText.str());
    assert(drainedReport.getCompletedRequestsCount() == 3);
    assert(drainedReport.getRejectedRequestsCount() == 0);
    assert(drainedReport.getCompletedRequests().size() == 3);
    assert(drainedReport.getRejectedRequests().empty());
    assert(originalReport.getCompletedRequestsCount() == 3 && "Collecting again must not change the previous report");
    assert(originalReport.averageWaitingTime() == 1.0f);
    assert(originalReport.averageResponseTime() == 4.0f);

    // test collectReport() - completed and rejected results across servers ///////////////////////////////////////////
    const SimulationReport rotationReport = rejectionRotation.collectReport();
    assert(rotationReport.getCompletedRequestsCount() == 3);
    assert(rotationReport.getRejectedRequestsCount() == 0);
    assert(rotationReport.getServerReports()[0].getTotalRequestsCount() == 1);
    assert(rotationReport.getServerReports()[1].getTotalRequestsCount() == 2);
    const SimulationReport drainedRotation = rejectionRotation.collectReport();
    assert(drainedRotation.getCompletedRequestsCount() == 3);
    assert(drainedRotation.getRejectedRequestsCount() == 0);

    // test operator<< - empty traffic and const Simulation ///////////////////////////////////////////
    const std::vector<std::unique_ptr<Server>> outputServers = makeServers({ComputeServer(60, 2.0f, 1, 1), ComputeServer(61, 1.0f, 1, 1)});
    const Simulation outputEmpty(outputServers, noTraffic, 12.0f, std::make_unique<RoundRobinStrategy>());
    std::ostringstream emptyState;
    std::ostream& returnedStream = (emptyState << outputEmpty);
    assert(&returnedStream == &emptyState && "Operator must return the supplied stream");
    std::ostringstream expectedEmptyState;
    expectedEmptyState << "Simulation State:\nCurrent Time: 0\nMaximum Time: 12\n"
                       << "Next Arrival Index: 0\nRouting Strategy: RoundRobinStrategy(currentIndex=0)\n"
                       << "Incoming Requests:\n\nServers:\n"
                       << *outputServers[0] << "\n" << *outputServers[1] << "\n";
    assert(emptyState.str() == expectedEmptyState.str());
    returnedStream << "end";
    assert(emptyState.str() == expectedEmptyState.str() + "end");

    // test operator<< - initial and stepped state with multiple servers ///////////////////////////////////////////
    const std::vector<Request> outputTraffic{Request(60, 1.0f, 4), Request(61, 2.0f, 1)};
    Simulation printableSimulation(outputServers, outputTraffic, 12.0f, std::make_unique<RoundRobinStrategy>());
    const Simulation& printableView = printableSimulation;
    std::ostringstream initialState;
    initialState << printableView;
    std::ostringstream expectedInitialState;
    expectedInitialState << "Simulation State:\nCurrent Time: 0\nMaximum Time: 12\n"
                         << "Next Arrival Index: 0\nRouting Strategy: RoundRobinStrategy(currentIndex=0)\nIncoming Requests:\n"
                         << "  " << outputTraffic[0] << "\n  " << outputTraffic[1] << "\n" << "\nServers:\n"
                         << *outputServers[0] << "\n" << *outputServers[1] << "\n";
    assert(initialState.str() == expectedInitialState.str() && "Output must preserve incoming and server order");
    result = printableSimulation.step();
    assertCurrentTime(printableSimulation, 1.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    std::vector<std::unique_ptr<Server>> expectedOutputServers = makeServers({ComputeServer(60, 2.0f, 1, 1), ComputeServer(61, 1.0f, 1, 1)});
    accepted = expectedOutputServers[0]->submitRequest(outputTraffic[0], 1.0f);
    assert(accepted);
    std::ostringstream steppedState;
    steppedState << printableView;
    std::ostringstream expectedSteppedState;
    expectedSteppedState << "Simulation State:\nCurrent Time: 1\nMaximum Time: 12\n"
                         << "Next Arrival Index: 1\nRouting Strategy: RoundRobinStrategy(currentIndex=1)\nIncoming Requests:\n"
                         << "  " << outputTraffic[0] << "\n  " << outputTraffic[1] << "\n" << "\nServers:\n"
                         << *expectedOutputServers[0] << "\n" << *expectedOutputServers[1] << "\n";
    assert(steppedState.str() == expectedSteppedState.str());
    std::ostringstream repeatedState;
    repeatedState << printableView;
    assert(repeatedState.str() == steppedState.str() && "Output must not advance simulation or consume queues");
    result = printableSimulation.step();
    assertCurrentTime(printableSimulation, 2.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = printableSimulation.step();
    assertCurrentTime(printableSimulation, 3.0f);
    assert(result == Simulation::StepResult::EventProcessed);
    result = printableSimulation.step();
    assert(result == Simulation::StepResult::Completed);
    std::ostringstream completedState;
    completedState << printableView;
    assert(completedState.str().find("Current Time: 3\n") != std::string::npos);
    assert(completedState.str().find("Next Arrival Index: 2\nRouting Strategy: RoundRobinStrategy(currentIndex=0)\n") != std::string::npos);
    const SimulationReport printedReport = printableSimulation.collectReport();
    assert(printedReport.getCompletedRequestsCount() == 2 && "Printing must preserve results for collection");
    assert(printedReport.getRejectedRequestsCount() == 0);
    assert(printedReport.averageWaitingTime() == 0.0f);
    assert(printedReport.averageResponseTime() == 1.5f);
    std::ostringstream chainedState;
    chainedState << outputEmpty << printableView;
    std::ostringstream drainedState;
    drainedState << printableView;
    assert(chainedState.str() == expectedEmptyState.str() + drainedState.str());

    // test operator<< - time limit state ///////////////////////////////////////////
    Simulation limitedOutput(outputServers, std::vector<Request>{Request(62, 5.0f, 1)}, 2.5f, std::make_unique<RoundRobinStrategy>());
    result = limitedOutput.step();
    assertCurrentTime(limitedOutput, 2.5f);
    assert(result == Simulation::StepResult::TimeLimitReached);
    std::ostringstream limitState;
    limitState << limitedOutput;
    assert(limitState.str().find("Current Time: 2.5\nMaximum Time: 2.5\n") != std::string::npos);
    assert(limitState.str().find("Next Arrival Index: 0\nRouting Strategy: RoundRobinStrategy(currentIndex=0)\n") != std::string::npos);

    // test fractional workUnit - full simulation and report ///////////////////////////////////////////
    Simulation fractionalSimulation(makeServers({ComputeServer(100, 2.0f, 1, 1)}),
        std::vector<Request>{Request(100, 0.0f, 1.5f), Request(101, 0.0f, 1.5f)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    result = fractionalSimulation.step();
    assert(result == Simulation::StepResult::EventProcessed);
    result = fractionalSimulation.step();
    assert(result == Simulation::StepResult::EventProcessed);
    assertCurrentTime(fractionalSimulation, 0.75f);
    result = fractionalSimulation.step();
    assert(result == Simulation::StepResult::EventProcessed);
    assertCurrentTime(fractionalSimulation, 1.5f);
    result = fractionalSimulation.step();
    assert(result == Simulation::StepResult::Completed);
    const SimulationReport fractionalSimulationReport = fractionalSimulation.collectReport();
    assert(fractionalSimulationReport.getCompletedRequestsCount() == 2);
    assert(fractionalSimulationReport.getRejectedRequestsCount() == 0);
    assert(fractionalSimulationReport.averageWaitingTime() == 0.375f);
    assert(fractionalSimulationReport.averageResponseTime() == 1.125f);
    assert(fractionalSimulationReport.getCompletedRequests()[0].getWorkUnit() == 1.5f);
    assert(fractionalSimulationReport.getCompletedRequests()[1].getWorkUnit() == 1.5f);
    const auto& serverStatistics = fractionalSimulationReport.getServerReports();
    assert(serverStatistics.size() == 1);
    assert(serverStatistics[0].getId() == 100);
    assert(serverStatistics[0].getCompletedRequestsCount() == 2);
    assert(serverStatistics[0].getRejectedRequestsCount() == 0);
    assert(serverStatistics[0].getTotalRequestsCount() == 2);
    assert(serverStatistics[0].getMaxWaitingQueueSize() == 1);
    std::ostringstream statisticsOutput;
    statisticsOutput << fractionalSimulationReport;
    assert(statisticsOutput.str().find(
        "Server Statistics:\n  Server 100: Completed=2, Rejected=0, Total=2, MaxWaitingQueueSize=1\n")
        != std::string::npos);
    const auto secondCollection = fractionalSimulation.collectReport();
    assert(statisticsOutput.str().find(
        "Average waiting=0.375 s, Max waiting=0.75 s, Average response=1.125 s, Max response=1.5 s")
        != std::string::npos);
    std::ostringstream repeatedTimingOutput;
    repeatedTimingOutput << secondCollection;
    assert(repeatedTimingOutput.str() == statisticsOutput.str());
    assert(secondCollection.getCompletedRequestsCount() == 2);
    assert(secondCollection.getServerReports().size() == 1);
    assert(secondCollection.getServerReports()[0].getCompletedRequestsCount() == 2);
    assert(fractionalSimulationReport.getCompletedRequestsCount() == 2);

    // Skip full A: accept on B, then C, then wrap around to B's queue.
    ComputeServer fullA(201, 1.0f, 0, 1);
    const bool seeded = fullA.submitRequest(Request(200, 0.0f, 10), 0.0f);
    assert(seeded);
    Simulation fallback(makeServers({fullA, ComputeServer(202, 1.0f, 1, 1), ComputeServer(203, 1.0f, 0, 1)}),
        std::vector<Request>{Request(201, 1.0f, 2), Request(202, 1.0f, 2),
                             Request(203, 1.0f, 2), Request(204, 1.0f, 2)}, 20.0f, std::make_unique<RoundRobinStrategy>());
    result = fallback.step();
    assert(result == Simulation::StepResult::EventProcessed);
    const auto arrivalReport = fallback.collectReport();
    assert(arrivalReport.getRejectedRequestsCount() == 1);
    assert(arrivalReport.getRejectedRequests()[0].getId() == 204);
    const auto& arrivalStats = arrivalReport.getServerReports();
    assert(arrivalStats.size() == 3);
    assert(arrivalStats[0].getTotalRequestsCount() == 1);
    assert(arrivalStats[0].getRejectedRequestsCount() == 0);
    assert(arrivalStats[1].getTotalRequestsCount() == 2);
    assert(arrivalStats[1].getRejectedRequestsCount() == 0);
    assert(arrivalStats[1].getMaxWaitingQueueSize() == 1);
    // The rejection belongs to the simulation, not to server C.
    assert(arrivalStats[2].getTotalRequestsCount() == 1);
    assert(arrivalStats[2].getRejectedRequestsCount() == 0);
    int fallbackSteps = 0;
    do {
        result = fallback.step();
        ++fallbackSteps;
    } while (result == Simulation::StepResult::EventProcessed && fallbackSteps < 10);
    assert(result == Simulation::StepResult::Completed);
    const auto fallbackReport = fallback.collectReport();
    assert(fallbackReport.getCompletedRequestsCount() == 4);
    assert(fallbackReport.getRejectedRequestsCount() == 1);
    const auto& fallbackCompleted = fallbackReport.getCompletedRequests();
    assert(fallbackCompleted[0].getId() == 200);
    assert(fallbackCompleted[1].getId() == 201);
    assert(fallbackCompleted[2].getId() == 203);
    assert(fallbackCompleted[3].getId() == 202);

    Simulation separateTimings(makeServers({ComputeServer(301, 1.0f, 0, 1), ComputeServer(302, 2.0f, 0, 1)}),
        std::vector<Request>{Request(301, 0.0f, 1.0f), Request(302, 0.0f, 0.5f)}, 10.0f, std::make_unique<RoundRobinStrategy>());
    for (int step = 0; step < 4; ++step) {
        result = separateTimings.step();
    }
    assert(result == Simulation::StepResult::Completed);
    const auto separateTimingReport = separateTimings.collectReport();
    assert(separateTimingReport.getServerReports().size() == 2);
    for (std::size_t index = 0; index < 2; ++index) {
        std::ostringstream serverTimingOutput;
        serverTimingOutput << separateTimingReport.getServerReports()[index];
        const std::string expected = index == 0
            ? "Average waiting=0 s, Max waiting=0 s, Average response=1 s, Max response=1 s"
            : "Average waiting=0 s, Max waiting=0 s, Average response=0.25 s, Max response=0.25 s";
        assert(serverTimingOutput.str().find(expected) != std::string::npos);
    }
    std::ostringstream unfinishedTimingOutput;
    unfinishedTimingOutput << lateCompletionReport;
    assert(unfinishedTimingOutput.str().find("Average waiting=N/A") != std::string::npos);
    Simulation preciseTime(makeServers({ComputeServer(401, 1.0, 0, 1)}),
        {Request(401, 16777216.0, 1.0)}, 16777218.0, std::make_unique<RoundRobinStrategy>());
    result = preciseTime.step();
    assert(result == Simulation::StepResult::EventProcessed);
    result = preciseTime.step();
    assert(result == Simulation::StepResult::EventProcessed);
    result = preciseTime.step();
    assert(result == Simulation::StepResult::Completed);
    assert(preciseTime.collectReport().getCompletedRequests()[0].responseTime() == 1.0);

    Simulation longDuration(makeServers({ComputeServer(402, 1e-30, 0, 1)}), {Request(402, 0.0, 1e30)}, 10.0, std::make_unique<RoundRobinStrategy>());
    result = longDuration.step();
    assert(result == Simulation::StepResult::EventProcessed);
    result = longDuration.step();
    assert(result == Simulation::StepResult::TimeLimitReached);
    assert(longDuration.collectReport().getCompletedRequestsCount() == 0);

    for (const double speed : {std::numeric_limits<double>::min(), 1.0}) {
        const double work = speed == 1.0 ? 1.0 : std::numeric_limits<double>::max();
        const double arrival = speed == 1.0 ? 1e20 : 0.0;
        Simulation invalidDuration(makeServers({ComputeServer(403, speed, 0, 1)}),
            {Request(403, arrival, work)}, 1e21, std::make_unique<RoundRobinStrategy>());
        bool durationRejected = false;
        try {
            invalidDuration.step();
        } catch (const SimulationTimeError&) {
            durationRejected = true;
        }
        assert(durationRejected);
        const auto failedReport = invalidDuration.collectReport();
        assert(failedReport.getServerReports()[0].getTotalRequestsCount() == 0);
    }

    ComputeServer historyServer(404, 1.0, 0, 1);
    const bool historyAccepted = historyServer.submitRequest(Request(404, 0.0, 1.0), 0.0);
    assert(historyAccepted);
    historyServer.completeActiveRequest(1.0);
    std::vector<Request> previouslyCollected;
    historyServer.collectCompletedRequests(previouslyCollected);
    Simulation preservedHistory(makeServers({historyServer}), {}, 10.0, std::make_unique<RoundRobinStrategy>());
    const auto preservedReport = preservedHistory.collectReport();
    assert(previouslyCollected.size() == 1);
    assert(preservedReport.getCompletedRequestsCount() == 1);
    assert(preservedReport.getServerReports()[0].getCompletedRequestsCount() == 1);

    bool duplicateServerRejected = false;
    try {
        const Simulation duplicateServers(makeServers({ComputeServer(405, 1.0, 0, 1), ComputeServer(405, 2.0, 0, 1)}), {}, 10.0, std::make_unique<RoundRobinStrategy>());
    } catch (const ConfigurationError&) {
        duplicateServerRejected = true;
    }
    assert(duplicateServerRejected);

    const std::vector<std::unique_ptr<Server>> policyServers = makeServers({ComputeServer(10, 1.0, 1, 1), ComputeServer(20, 2.0, 1, 1)});
    const std::vector<Request> policyTraffic{Request(501, 0.0, 4.0), Request(502, 1.0, 4.0)};
    Simulation least(policyServers, policyTraffic, 20.0, std::make_unique<LeastLoadedStrategy>());
    Simulation fast(policyServers, policyTraffic, 20.0, std::make_unique<FastestServerStrategy>());
    auto policyStep = least.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    policyStep = fast.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    assert(least.collectReport().getServerReports()[0].getTotalRequestsCount() == 1);
    assert(fast.collectReport().getServerReports()[1].getTotalRequestsCount() == 1);
    policyStep = least.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    policyStep = fast.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    assert(least.collectReport().getServerReports()[1].getTotalRequestsCount() == 1);
    assert(fast.collectReport().getServerReports()[1].getTotalRequestsCount() == 2);

    Simulation original(policyServers, policyTraffic, 20.0, std::make_unique<RoundRobinStrategy>());
    policyStep = original.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    Simulation copied(original);
    Simulation assigned(policyServers, {}, 20.0, std::make_unique<FastestServerStrategy>());
    assigned = original;
    assigned = std::as_const(assigned);
    policyStep = original.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    assert(copied.collectReport().getServerReports()[1].getTotalRequestsCount() == 0);
    policyStep = copied.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    policyStep = assigned.step();
    assert(policyStep == Simulation::StepResult::EventProcessed);
    assert(copied.collectReport().getServerReports()[1].getTotalRequestsCount() == 1);
    assert(assigned.collectReport().getServerReports()[1].getTotalRequestsCount() == 1);
    std::istringstream databaseConfig(R"([
        {"id":1,"type":"database","processing_speed":2,"waiting_queue_limit":0,"capacity":1,"access_time":0.25}
    ])");
    const auto databaseServers = fileLoading::loadServersFromFile(databaseConfig);
    Simulation database(databaseServers, {Request(900, 0.0, 2.0)}, 2.0,
        std::make_unique<RoundRobinStrategy>());
    const auto arrival = database.step();
    assert(arrival == Simulation::StepResult::EventProcessed);
    Simulation clonedDatabase(database);
    const auto completion = clonedDatabase.step();
    assert(completion == Simulation::StepResult::EventProcessed);
    const auto databaseReport = clonedDatabase.collectReport();
    assert(databaseReport.getCompletedRequestsCount() == 1);
    assert(databaseReport.averageResponseTime() == 1.25);
    assert(database.collectReport().getCompletedRequestsCount() == 0);

    std::istringstream mixedConfig(R"([
        {"id":1,"type":"network","processing_speed":2,"waiting_queue_limit":0,"capacity":1,"bandwidth_bytes_per_second":1000000},
        {"id":2,"processing_speed":2,"waiting_queue_limit":0,"capacity":1},
        {"id":3,"type":"network","processing_speed":2,"waiting_queue_limit":0,"capacity":1,"bandwidth_bytes_per_second":500000}
    ])");
    std::istringstream transferInput(R"([
        {"id":901,"arrival_time":0,"work_units":2,"transfer_bytes":500000}
    ])");
    const auto mixedServers = fileLoading::loadServersFromFile(mixedConfig);
    const auto transferRequests = fileLoading::loadRequestsFromFile(transferInput);
    Simulation network(mixedServers, transferRequests, 2.0, std::make_unique<RoundRobinStrategy>());
    while (network.step() == Simulation::StepResult::EventProcessed) {}
    const auto networkReport = network.collectReport();
    assert(networkReport.getCompletedRequestsCount() == 1);
    assert(networkReport.averageResponseTime() == 1.5);

    std::ostringstream networkState;
    networkState << network;
    std::ostringstream expectedBandwidth;
    expectedBandwidth << "Total configured network bandwidth: " << 1500000.0 << " bytes/s";
    assert(networkState.str().find(expectedBandwidth.str()) != std::string::npos);
    assert(networkState.str().find("Type: network | Bandwidth: ") != std::string::npos);
    assert(networkState.str().find("Type: compute") != std::string::npos);

    std::istringstream retryInput(R"([
        {"id":1,"arrival_time":0,"work_units":2},
        {"id":2,"arrival_time":0,"work_units":1,"max_retries":1,"retry_delay":2},
        {"id":3,"arrival_time":0,"work_units":1,"max_retries":1,"retry_delay":1}
    ])");
    const auto retryRequests = fileLoading::loadRequestsFromFile(retryInput);
    const auto retryServers = makeServers({ComputeServer(1, 1.0, 0, 1)});
    Simulation noRetry(retryServers, retryRequests, 4.0, std::make_unique<RoundRobinStrategy>());
    while (noRetry.step() == Simulation::StepResult::EventProcessed) {}
    const auto noRetryReport = noRetry.collectReport();
    assert(noRetryReport.getCompletedRequestsCount() == 1);
    assert(noRetryReport.getRejectedRequestsCount() == 2);
    assert(noRetryReport.rejectedAttemptCount() == 2);

    Simulation retrySimulation(retryServers, retryRequests, 4.0, std::make_unique<RoundRobinStrategy>(), true);
    const auto firstRetryEvent = retrySimulation.step();
    assert(firstRetryEvent == Simulation::StepResult::EventProcessed);
    const auto pendingReport = retrySimulation.collectReport();
    assert(pendingReport.rejectedAttemptCount() == 2);
    assert(pendingReport.getRejectedRequestsCount() == 0);

    Simulation retryCopy(retrySimulation);
    while (retryCopy.step() == Simulation::StepResult::EventProcessed) {}
    const auto retryReport = retryCopy.collectReport();
    assert(retryReport.getCompletedRequestsCount() == 2);
    assert(retryReport.getRejectedRequestsCount() == 1);
    assert(retryReport.rejectedAttemptCount() == 3);
    assert(retryReport.getCompletedRequests().back().getId() == 2);
    assert(retryReport.getCompletedRequests().back().responseTime() == 3.0);
    assert(retryReport.getCompletedRequests().back().waitingTime() == 0.0);
    assert(retryReport.getRejectedRequests().front().getId() == 3);

    Simulation shortRetry(retryServers, retryRequests, 0.5, std::make_unique<RoundRobinStrategy>(), true);
    const auto shortRetryEvent = shortRetry.step();
    assert(shortRetryEvent == Simulation::StepResult::EventProcessed);
    const auto shortRetryLimit = shortRetry.step();
    assert(shortRetryLimit == Simulation::StepResult::TimeLimitReached);
    const auto shortReport = shortRetry.collectReport();
    assert(shortReport.getCompletedRequestsCount() == 0);
    assert(shortReport.getRejectedRequestsCount() == 0);
    assert(shortReport.rejectedAttemptCount() == 2);
}
