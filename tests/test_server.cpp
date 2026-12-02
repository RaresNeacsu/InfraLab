#include "core/servers/ComputeServer.h"
#include "errors/RequestStateError.h"
#include "errors/ConfigurationError.h"
#undef NDEBUG
#include <array>
#include <cassert>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/servers/Server.h"

void testServer()
{
    bool caught = false;
    // test constructor and getters ///////////////////////////////////////////
    const ComputeServer initial(3, 2.5f, 2, 1);
    assert(initial.getId() == 3);
    assert(initial.getProcessingSpeed() == 2.5f);
    assert(initial.getWaitingQueueLimit() == 2);
    assert(initial.getCapacity() == 1);
    assert(initial.getActiveQueueSize() == 0);
    assert(initial.getWaitingQueueSize() == 0);
    assert(initial.getCompletedQueueSize() == 0);

    caught = false;
    try
    {
        ComputeServer invalid(0, 2.5f, 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(-1, 2.5f, 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, 2.5f, 2, 0);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, 2.5f, 2, -1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, 0.0f, 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, -1.0f, 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, std::numeric_limits<float>::quiet_NaN(), 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, std::numeric_limits<float>::infinity(), 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, -std::numeric_limits<float>::infinity(), 2, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");
    caught = false;
    try
    {
        ComputeServer invalid(1, 2.5f, -1, 1);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "Expected invalid ComputeServer parameters to throw");

    // test submitRequest() - direct admission and rejection ///////////////////////////////////////////
    Request first(1, 1.0f, 4);
    Request second(2, 1.0f, 1);
    ComputeServer direct(4, 2.0f, 0, 1);
    bool accepted = direct.submitRequest(first, 1.25f);
    assert(accepted);
    assert(direct.getActiveQueueSize() == 1);
    assert(direct.getWaitingQueueSize() == 0);
    assert(first.getState() == Request::State::PENDING);
    assert(first.getStartTime() == -1.0f);
    accepted = direct.submitRequest(second, 1.25f);
    assert(!accepted && "Full server with no waiting slots must refuse admission");
    assert(second.getState() == Request::State::PENDING && "Refusal must modify only the server copy");
    assert(direct.getActiveQueueSize() == 1);
    assert(direct.getWaitingQueueSize() == 0);
    assert(direct.getCompletedQueueSize() == 0);
    direct.completeActiveRequest(3.0f);
    assert(direct.getActiveQueueSize() == 1);
    direct.completeActiveRequest(3.25f);
    assert(direct.getActiveQueueSize() == 0);
    assert(direct.getCompletedQueueSize() == 1);
    accepted = direct.submitRequest(second, 3.25f);
    assert(accepted && "Completed requests must release processing capacity");
    direct.completeActiveRequest(3.75f);
    assert(direct.getCompletedQueueSize() == 2);

    // test submitRequest() - waiting queue and FIFO priority ///////////////////////////////////////////
    ComputeServer fifo(5, 2.0f, 1, 1);
    accepted = fifo.submitRequest(first, 1.0f);
    assert(accepted);
    accepted = fifo.submitRequest(second, 1.0f);
    assert(accepted);
    assert(fifo.getActiveQueueSize() == 1);
    assert(fifo.getWaitingQueueSize() == 1);
    Request newcomer(3, 1.0f, 8);
    accepted = fifo.submitRequest(newcomer, 1.0f);
    assert(!accepted);
    fifo.waitingQueueToActive(1.5f);
    assert(fifo.getWaitingQueueSize() == 1);
    assert(fifo.getActiveQueueSize() == 1);
    fifo.completeActiveRequest(3.0f);
    assert(fifo.getCompletedQueueSize() == 1);
    assert(fifo.getActiveQueueSize() == 0);
    assert(fifo.getWaitingQueueSize() == 1);
    accepted = fifo.submitRequest(newcomer, 3.0f);
    assert(accepted && "Admission must first give available capacity to older waiting Requests");
    assert(fifo.getActiveQueueSize() == 1);
    assert(fifo.getWaitingQueueSize() == 1);
    fifo.completeActiveRequest(3.5f);
    assert(fifo.getCompletedQueueSize() == 2 && "Older short Request must run before the newcomer");
    assert(fifo.getActiveQueueSize() == 0);
    fifo.waitingQueueToActive(3.5f);
    assert(fifo.getWaitingQueueSize() == 0);
    assert(fifo.getActiveQueueSize() == 1);
    fifo.completeActiveRequest(7.5f);
    assert(fifo.getCompletedQueueSize() == 3);

    // test submitRequest() - invalid arguments and states ///////////////////////////////////////////
    const std::array<float, 4> invalidTimes = {
        -1.0f, std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()
    };
    ComputeServer validation(6, 2.0f, 1, 1);
    for (float time : invalidTimes)
    {
        caught = false;
        try
        {
            validation.submitRequest(first, time);
        }
        catch (const ConfigurationError&)
        {
            caught = true;
        }
        assert(caught && "Invalid admission time must throw");
        assert(validation.getWaitingQueueSize() == 0);
        assert(validation.getActiveQueueSize() == 0);
        assert(validation.getCompletedQueueSize() == 0);
    }
    caught = false;
    try
    {
        validation.submitRequest(first, 0.5f);
    }
    catch (const ConfigurationError&)
    {
        caught = true;
    }
    assert(caught && "A Request must not be admitted before arrival");
    Request started(4, 0.0f, 1);
    started.start(0.0f);
    Request completed = started;
    completed.complete(1.0f);
    Request rejected(5, 0.0f, 1);
    rejected.reject();
    const std::array<Request, 3> invalidRequests = {started, completed, rejected};
    for (const Request& request : invalidRequests)
    {
        caught = false;
        try
        {
            validation.submitRequest(request, 1.0f);
        }
        catch (const RequestStateError&)
        {
            caught = true;
        }
        assert(caught && "Only pending Requests may be admitted");
        assert(validation.getWaitingQueueSize() == 0);
        assert(validation.getActiveQueueSize() == 0);
    }
    accepted = validation.submitRequest(first, 1.0f);
    assert(accepted && "Valid admission must work after failed admissions");
    accepted = validation.submitRequest(second, 1.0f);
    assert(accepted);
    for (float time : invalidTimes)
    {
        caught = false;
        try
        {
            validation.submitRequest(newcomer, time);
        }
        catch (const ConfigurationError&)
        {
            caught = true;
        }
        assert(caught && "Invalid admission time must throw even when full");
        assert(validation.getActiveQueueSize() == 1);
        assert(validation.getWaitingQueueSize() == 1);
    }

    // test waitingQueueToActive() ///////////////////////////////////////////
    ComputeServer transfer(7, 2.0f, 2, 2);
    transfer.waitingQueueToActive(0.0f);
    assert(transfer.getActiveQueueSize() == 0);
    accepted = transfer.submitRequest(first, 1.0f);
    assert(accepted);
    accepted = transfer.submitRequest(first, 1.0f);
    assert(accepted);
    accepted = transfer.submitRequest(second, 1.0f);
    assert(accepted);
    accepted = transfer.submitRequest(newcomer, 1.0f);
    assert(accepted);
    transfer.completeActiveRequest(3.0f);
    assert(transfer.getActiveQueueSize() == 0);
    assert(transfer.getCompletedQueueSize() == 2);
    assert(transfer.getWaitingQueueSize() == 2);
    for (float time : invalidTimes)
    {
        caught = false;
        try
        {
            transfer.waitingQueueToActive(time);
        }
        catch (const ConfigurationError&)
        {
            caught = true;
        }
        assert(caught && "Invalid start time must preserve waiting Requests");
        assert(transfer.getWaitingQueueSize() == 2);
        assert(transfer.getActiveQueueSize() == 0);
        assert(transfer.getCompletedQueueSize() == 2);
    }
    transfer.waitingQueueToActive(3.0f);
    assert(transfer.getWaitingQueueSize() == 0);
    assert(transfer.getActiveQueueSize() == 2 && "Transfer must fill all available slots");
    transfer.completeActiveRequest(3.5f);
    assert(transfer.getActiveQueueSize() == 1);
    assert(transfer.getCompletedQueueSize() == 3);
    transfer.completeActiveRequest(7.0f);
    assert(transfer.getActiveQueueSize() == 0);
    assert(transfer.getCompletedQueueSize() == 4);

    // test completeActiveRequest() - concurrent requests ///////////////////////////////////////////
    ComputeServer concurrent(8, 2.0f, 0, 2);
    accepted = concurrent.submitRequest(first, 1.0f);
    assert(accepted);
    accepted = concurrent.submitRequest(second, 1.0f);
    assert(accepted);
    for (float time : invalidTimes)
    {
        caught = false;
        try
        {
            concurrent.completeActiveRequest(time);
        }
        catch (const ConfigurationError&)
        {
            caught = true;
        }
        assert(caught);
        assert(concurrent.getActiveQueueSize() == 2);
        assert(concurrent.getCompletedQueueSize() == 0);
    }
    concurrent.completeActiveRequest(1.25f);
    assert(concurrent.getActiveQueueSize() == 2);
    concurrent.completeActiveRequest(1.5f);
    assert(concurrent.getActiveQueueSize() == 1);
    assert(concurrent.getCompletedQueueSize() == 1);
    concurrent.completeActiveRequest(3.0f);
    assert(concurrent.getActiveQueueSize() == 0);
    assert(concurrent.getCompletedQueueSize() == 2);
    concurrent.completeActiveRequest(10.0f);
    assert(concurrent.getCompletedQueueSize() == 2 && "Repeated updates must not duplicate completions");

    // test completeActiveRequest() - late update ///////////////////////////////////////////
    ComputeServer overdue(9, 2.0f, 0, 2);
    accepted = overdue.submitRequest(first, 1.0f);
    assert(accepted);
    accepted = overdue.submitRequest(second, 1.0f);
    assert(accepted);
    overdue.completeActiveRequest(10.0f);
    assert(overdue.getActiveQueueSize() == 0);
    assert(overdue.getCompletedQueueSize() == 2 && "One update must complete all due Requests");

    // test operator<< - empty server and chaining ///////////////////////////////////////////
    const ComputeServer printableEmpty(10, 2.5f, 3, 2);
    std::ostringstream emptyOutput;
    std::ostream& returnedStream = (emptyOutput << printableEmpty);
    assert(&returnedStream == &emptyOutput);
    const std::string emptyText =
        "Server ID: 10 | Processing Speed: 2.5 workunits/sec per request\n"
        "Type: compute\n"
        "Waiting (0/3)\n    (none)\nActive (0/2)\n    (none)\nCompleted (0)\n    (none)\n"
        "Rejected (0)\nTotal (0)\nMax Waiting Queue Size (0)\n";
    assert(emptyOutput.str() == emptyText);
    returnedStream << "end";
    assert(emptyOutput.str() == emptyText + "end");
    // test completeActiveRequest() - empty server ///////////////////////////////////////////
    ComputeServer empty(11, 2.0f, 0, 1);
    empty.completeActiveRequest(0.0f);
    for (float time : invalidTimes)
    {
        caught = false;
        try
        {
            empty.completeActiveRequest(time);
        }
        catch (const ConfigurationError&)
        {
            caught = true;
        }
        assert(caught && "Completion must validate time even with no active Requests");
        assert(empty.getCompletedQueueSize() == 0);
    }

    // test operator<< - request queues and timing ///////////////////////////////////////////
    ComputeServer report(12, 2.0f, 2, 1);
    Request done(21, 1.0f, 4);
    Request waiting(22, 1.5f, 1);
    accepted = report.submitRequest(done, 1.5f);
    assert(accepted);
    accepted = report.submitRequest(waiting, 2.0f);
    assert(accepted);
    const ComputeServer& constReport = report;
    std::ostringstream beforeOutput;
    beforeOutput << constReport;
    const std::string beforeText =
        "Server ID: 12 | Processing Speed: 2 workunits/sec per request\n"
        "Type: compute\n"
        "Waiting (1/2)\n    Request #22 | Arrival: 1.5 s | Work units: 1 | State: PENDING\n"
        "Active (1/1)\n    Request #21 | Arrival: 1 s | Work units: 4 | State: IN_PROGRESS"
        "\n    Start: 1.5 s | Waiting: 0.5 s\nCompleted (0)\n    (none)\n"
        "Rejected (0)\nTotal (2)\nMax Waiting Queue Size (1)\n";
    assert(beforeOutput.str() == beforeText);
    std::ostringstream repeatedOutput;
    repeatedOutput << constReport;
    assert(repeatedOutput.str() == beforeText && "Output must not consume queues");
    report.completeActiveRequest(10.0f);
    std::ostringstream lateOutput;
    lateOutput << constReport;
    const std::string lateText =
        "Server ID: 12 | Processing Speed: 2 workunits/sec per request\n"
        "Type: compute\n"
        "Waiting (1/2)\n    Request #22 | Arrival: 1.5 s | Work units: 1 | State: PENDING\n"
        "Active (0/1)\n    (none)\n"
        "Completed (1)\n    Request #21 | Arrival: 1 s | Work units: 4 | State: COMPLETED"
        "\n    Start: 1.5 s | Finish: 3.5 s | Waiting: 0.5 s | Response: 2.5 s\n"
        "Rejected (0)\nTotal (2)\nMax Waiting Queue Size (1)\n";
    assert(lateOutput.str() == lateText && "Late update must preserve scheduled completion, not observation time");
    report.waitingQueueToActive(10.0f);
    report.completeActiveRequest(10.5f);
    assert(report.getCompletedQueueSize() == 2);
    assert(report.getWaitingQueueSize() == 0);
    assert(report.getActiveQueueSize() == 0);
    std::ostringstream finalOutput;
    finalOutput << constReport;
    assert(finalOutput.str().find("\n    Start: 10 s | Finish: 10.5 s | Waiting: 8.5 s | Response: 9 s") != std::string::npos);
    assert(done.getState() == Request::State::PENDING);
    assert(waiting.getState() == Request::State::PENDING);
    std::ostringstream chainedOutput;
    chainedOutput << printableEmpty << constReport;
    assert(chainedOutput.str() == emptyText + finalOutput.str());

    // Collection returns cumulative snapshots and replaces destination contents.
    ComputeServer collection(13, 2.0, 1, 2);
    std::vector<Request> collectedCompleted{Request(30, 0.0, 1.0)};
    std::vector<Request> collectedRejected{Request(30, 0.0, 1.0)};
    collection.collectCompletedRequests(collectedCompleted);
    collection.collectRejectedRequests(collectedRejected);
    assert(collectedCompleted.empty());
    assert(collectedRejected.empty());
    for (int id = 31; id <= 35; ++id) {
        const bool admitted = collection.submitRequest(Request(id, 0.0, 1.0), 0.0);
        assert(admitted == (id <= 33));
    }
    collection.completeActiveRequest(0.5);
    const ComputeServer& collectionView = collection;
    collectionView.collectCompletedRequests(collectedCompleted);
    collectionView.collectRejectedRequests(collectedRejected);
    assert(collectedCompleted.size() == 2);
    assert(collectedCompleted[0].getId() == 31);
    assert(collectedCompleted[1].getId() == 32);
    assert(collectedCompleted[0].responseTime() == 0.5);
    assert(collectedRejected.size() == 2);
    assert(collectedRejected[0].getId() == 34);
    assert(collectedRejected[1].getId() == 35);
    assert(collectedRejected[0].getState() == Request::State::REJECTED);
    collectionView.collectCompletedRequests(collectedCompleted);
    collectionView.collectRejectedRequests(collectedRejected);
    assert(collectedCompleted.size() == 2);
    assert(collectedRejected.size() == 2);
    assert(collection.getCompletedQueueSize() == 2);
    assert(collection.getWaitingQueueSize() == 1);
    collection.waitingQueueToActive(0.5);
    collection.completeActiveRequest(1.0);
    collectionView.collectCompletedRequests(collectedCompleted);
    assert(collectedCompleted.size() == 3);
    assert(collectedCompleted[2].getId() == 33);
    assert(collectedCompleted[2].waitingTime() == 0.5);
    assert(collection.getCompletedQueueSize() == 3);

    // test nextCompletionTime() ///////////////////////////////////////////
    ComputeServer completionQuery(15, 2.0f, 1, 2);
    const ComputeServer& query = completionQuery;
    assert(query.nextCompletionTime() == std::numeric_limits<float>::infinity() &&
           "Idle server must return positive infinity");

    Request longer(40, 5.0f, 5);
    accepted = completionQuery.submitRequest(longer, 5.0f);
    assert(accepted);
    assert(query.nextCompletionTime() == 7.5f &&
           "Start 5 plus work 5 divided by speed 2 must finish at 7.5");

    Request shorter(41, 5.0f, 2);
    accepted = completionQuery.submitRequest(shorter, 5.0f);
    assert(accepted);
    Request stillWaiting(42, 5.0f, 1);
    accepted = completionQuery.submitRequest(stillWaiting, 5.0f);
    assert(accepted);
    assert(query.getActiveQueueSize() == 2);
    assert(query.getWaitingQueueSize() == 1);
    assert(query.getCompletedQueueSize() == 0);
    assert(query.nextCompletionTime() == 6.0f &&
           "The shorter Request must determine the next completion despite being inserted second");
    assert(query.nextCompletionTime() == 6.0f &&
           "Repeated queries must return the same time");
    assert(query.getActiveQueueSize() == 2 && "Query must not consume active Requests");
    assert(query.getWaitingQueueSize() == 1 && "Query must not start waiting Requests");
    assert(query.getCompletedQueueSize() == 0 && "Query must not complete Requests");

    completionQuery.completeActiveRequest(6.0f);
    assert(query.getActiveQueueSize() == 1);
    assert(query.getCompletedQueueSize() == 1);
    assert(query.nextCompletionTime() == 7.5f &&
           "After the earliest completion the remaining Request must determine the next time");
    completionQuery.completeActiveRequest(7.5f);
    assert(query.getActiveQueueSize() == 0);
    assert(query.getCompletedQueueSize() == 2);
    assert(query.getWaitingQueueSize() == 1);
    assert(query.nextCompletionTime() == std::numeric_limits<float>::infinity() &&
           "With no active Requests the result must be positive infinity, even with waiting Requests");

    // test operator= - populated servers and replacement of old state ///////////////////////////////////////////
    ComputeServer assignmentSource(70, 2.0f, 1, 2);
    accepted = assignmentSource.submitRequest(Request(70, 0.0f, 8), 0.0f);
    assert(accepted);
    accepted = assignmentSource.submitRequest(Request(71, 0.0f, 1), 0.0f);
    assert(accepted);
    accepted = assignmentSource.submitRequest(Request(72, 0.0f, 2), 0.0f);
    assert(accepted);
    accepted = assignmentSource.submitRequest(Request(73, 0.0f, 1), 0.0f);
    assert(!accepted);
    assignmentSource.completeActiveRequest(0.5f);
    // Source now has one active, one waiting, one completed and one rejected.
    ComputeServer assignmentTarget(80, 1.0f, 1, 1);
    accepted = assignmentTarget.submitRequest(Request(80, 0.0f, 1), 0.0f);
    assert(accepted);
    accepted = assignmentTarget.submitRequest(Request(81, 0.0f, 2), 0.0f);
    assert(accepted);
    accepted = assignmentTarget.submitRequest(Request(82, 0.0f, 1), 0.0f);
    assert(!accepted);
    assignmentTarget.completeActiveRequest(1.0f);
    const ComputeServer& sourceView = assignmentSource;
    const ComputeServer& assignmentResult = (assignmentTarget = sourceView);
    assert(&assignmentResult == &assignmentTarget && "Assignment must return the destination by reference");
    assert(assignmentTarget.getId() == 70);
    assert(assignmentTarget.getProcessingSpeed() == 2.0f);
    assert(assignmentTarget.getCapacity() == 2);
    assert(assignmentTarget.getWaitingQueueLimit() == 1);
    assert(assignmentTarget.getWaitingQueueSize() == 1);
    assert(assignmentTarget.getActiveQueueSize() == 1);
    assert(assignmentTarget.getCompletedQueueSize() == 1);
    assert(assignmentTarget.nextCompletionTime() == 4.0f);
    std::ostringstream sourceBeforeAssignment;
    sourceBeforeAssignment << sourceView;
    std::ostringstream targetAfterAssignment;
    targetAfterAssignment << assignmentTarget;
    assert(targetAfterAssignment.str() == sourceBeforeAssignment.str());

    // test operator= - self assignment and chaining ///////////////////////////////////////////
    const ComputeServer& selfAlias = assignmentTarget;
    const ComputeServer& selfResult = (assignmentTarget = selfAlias);
    assert(&selfResult == &assignmentTarget);
    std::ostringstream afterSelfAssignment;
    afterSelfAssignment << assignmentTarget;
    assert(afterSelfAssignment.str() == targetAfterAssignment.str());
    ComputeServer chainFirst(90, 1.0f, 0, 1);
    ComputeServer chainSecond(91, 3.0f, 0, 1);
    chainFirst = chainSecond = sourceView;
    std::ostringstream chainFirstOutput;
    std::ostringstream chainSecondOutput;
    chainFirstOutput << chainFirst;
    chainSecondOutput << chainSecond;
    assert(chainFirstOutput.str() == sourceBeforeAssignment.str());
    assert(chainSecondOutput.str() == sourceBeforeAssignment.str());

    // test operator= - independent copied histories and future processing ///////////////////////////////////////////
    std::vector<Request> targetCompleted;
    std::vector<Request> targetRejected;
    assignmentTarget.collectCompletedRequests(targetCompleted);
    assignmentTarget.collectRejectedRequests(targetRejected);
    assert(targetCompleted.size() == 1 && targetCompleted[0].getId() == 71);
    assert(targetCompleted[0].responseTime() == 0.5f);
    assert(targetRejected.size() == 1 && targetRejected[0].getId() == 73);
    assert(targetRejected[0].getState() == Request::State::REJECTED);
    assert(assignmentSource.getCompletedQueueSize() == 1);
    assignmentTarget.waitingQueueToActive(1.0f);
    assert(assignmentTarget.getWaitingQueueSize() == 0);
    assert(assignmentTarget.getActiveQueueSize() == 2);
    assert(assignmentSource.getWaitingQueueSize() == 1);
    assert(assignmentSource.getActiveQueueSize() == 1);
    assignmentTarget.completeActiveRequest(4.0f);
    assignmentTarget.collectCompletedRequests(targetCompleted);
    assert(targetCompleted.size() == 3);
    assert(targetCompleted[1].getId() == 70);
    assert(targetCompleted[1].responseTime() == 4.0f);
    assert(targetCompleted[2].getId() == 72);
    assert(targetCompleted[2].waitingTime() == 1.0f);
    assert(targetCompleted[2].responseTime() == 2.0f);
    std::ostringstream unchangedSource;
    unchangedSource << sourceView;
    assert(unchangedSource.str() == sourceBeforeAssignment.str());
    std::vector<Request> sourceRejected;
    assignmentSource.collectRejectedRequests(sourceRejected);
    assert(sourceRejected.size() == 1 && sourceRejected[0].getId() == 73 &&
           "Collecting the copy must not drain the source rejection history");
    assignmentTarget.collectRejectedRequests(targetRejected);
    assert(targetRejected.size() == 1 && "Repeated collection must preserve the copied history");

    // test operator= - empty source clears every destination queue ///////////////////////////////////////////
    const ComputeServer emptyAssignmentSource(92, 3.5f, 0, 1);
    chainFirst = emptyAssignmentSource;
    assert(chainFirst.getId() == 92);
    assert(chainFirst.getProcessingSpeed() == 3.5f);
    assert(chainFirst.getCapacity() == 1);
    assert(chainFirst.getWaitingQueueLimit() == 0);
    assert(chainFirst.getWaitingQueueSize() == 0);
    assert(chainFirst.getActiveQueueSize() == 0);
    assert(chainFirst.getCompletedQueueSize() == 0);
    assert(chainFirst.nextCompletionTime() == std::numeric_limits<float>::infinity());
    std::vector<Request> clearedCompleted;
    std::vector<Request> clearedRejected;
    chainFirst.collectCompletedRequests(clearedCompleted);
    chainFirst.collectRejectedRequests(clearedRejected);
    assert(clearedCompleted.empty());
    assert(clearedRejected.empty() && "Empty source must replace old rejected history too");
    // Mutating the original after assignment must not affect another copy.
    assignmentSource.completeActiveRequest(4.0f);
    assert(chainSecond.getActiveQueueSize() == 1);
    assert(chainSecond.getCompletedQueueSize() == 1);
    assert(chainSecond.getWaitingQueueSize() == 1);

    // test fractional workUnit - scheduling and collection ///////////////////////////////////////////
    ComputeServer fractionalServer(100, 2.0f, 1, 1);
    accepted = fractionalServer.submitRequest(Request(100, 1.0f, 2.5f), 1.0f);
    assert(accepted);
    assert(fractionalServer.nextCompletionTime() == 2.25f);
    fractionalServer.completeActiveRequest(2.0f);
    assert(fractionalServer.getActiveQueueSize() == 1 && "Fractional work must not finish at the truncated time");
    fractionalServer.completeActiveRequest(2.25f);
    std::vector<Request> fractionalResults;
    fractionalServer.collectCompletedRequests(fractionalResults);
    assert(fractionalResults.size() == 1);
    assert(fractionalResults[0].getWorkUnit() == 2.5f);
    assert(fractionalResults[0].responseTime() == 1.25f);
    assert(fractionalServer.getActiveQueueSize() == 0);

    // Four simultaneous arrivals: one active, two waiting, one rejected.
    ComputeServer statisticsServer(101, 1.0f, 2, 1);
    const auto checkStatistics = [](const ComputeServer& server, int expectedCompleted,
                                    int expectedRejected, int expectedTotal, int expectedPeak) {
        int completedCount = -1;
        int rejectedCount = -1;
        int totalCount = -1;
        int queuePeak = -1;
        server.collectServerStatistics(completedCount, rejectedCount, totalCount, queuePeak);
        assert(completedCount == expectedCompleted);
        assert(rejectedCount == expectedRejected);
        assert(totalCount == expectedTotal);
        assert(queuePeak == expectedPeak);
    };
    checkStatistics(statisticsServer, 0, 0, 0, 0);
    for (int requestId = 101; requestId <= 104; ++requestId) {
        const bool wasAccepted = statisticsServer.submitRequest(
            Request(requestId, 0.0f, 1.0f), 0.0f);
        assert(wasAccepted == (requestId != 104));
    }
    assert(statisticsServer.getActiveQueueSize() == 1);
    assert(statisticsServer.getWaitingQueueSize() == 2);
    checkStatistics(statisticsServer, 0, 1, 4, 2);
    std::ostringstream statisticsBeforeProcessing;
    statisticsBeforeProcessing << statisticsServer;
    assert(statisticsBeforeProcessing.str().find("Rejected (1)\n") != std::string::npos);
    assert(statisticsBeforeProcessing.str().find("Total (4)\n") != std::string::npos);
    assert(statisticsBeforeProcessing.str().find("Max Waiting Queue Size (2)\n") != std::string::npos);

    std::vector<Request> statisticsRejected;
    statisticsServer.collectRejectedRequests(statisticsRejected);
    assert(statisticsRejected.size() == 1);
    assert(statisticsRejected[0].getId() == 104);
    assert(statisticsRejected[0].getState() == Request::State::REJECTED);
    checkStatistics(statisticsServer, 0, 1, 4, 2);

    for (int time = 1; time <= 3; ++time) {
        statisticsServer.completeActiveRequest(static_cast<float>(time));
        statisticsServer.waitingQueueToActive(static_cast<float>(time));
        checkStatistics(statisticsServer, time, 1, 4, 2);
    }
    assert(statisticsServer.getActiveQueueSize() == 0);
    assert(statisticsServer.getWaitingQueueSize() == 0);
    std::vector<Request> statisticsCompleted;
    statisticsServer.collectCompletedRequests(statisticsCompleted);
    assert(statisticsCompleted.size() == 3);
    for (std::size_t index = 0; index < statisticsCompleted.size(); ++index) {
        assert(statisticsCompleted[index].getId() == 101 + static_cast<int>(index));
        assert(statisticsCompleted[index].getState() == Request::State::COMPLETED);
    }
    // Collecting requests must preserve historical counters and the queue peak.
    assert(statisticsServer.getCompletedQueueSize() == 3);
    checkStatistics(statisticsServer, 3, 1, 4, 2);
    checkStatistics(statisticsServer, 3, 1, 4, 2);
    const ComputeServer statisticsCopy(statisticsServer);
    checkStatistics(statisticsCopy, 3, 1, 4, 2);
    ComputeServer statisticsAssigned(102, 1.0f, 0, 1);
    statisticsAssigned = statisticsServer;
    checkStatistics(statisticsAssigned, 3, 1, 4, 2);
    const ComputeServer emptyStatistics(103, 1.0f, 0, 1);
    statisticsAssigned = emptyStatistics;
    checkStatistics(statisticsAssigned, 0, 0, 0, 0);
    std::ostringstream statisticsAfterCollection;
    statisticsAfterCollection << statisticsServer;
    assert(statisticsAfterCollection.str().find("Completed (3)\n") != std::string::npos);
    assert(statisticsAfterCollection.str().find("Rejected (1)\n") != std::string::npos);
    assert(statisticsAfterCollection.str().find("Total (4)\n") != std::string::npos);
    assert(statisticsAfterCollection.str().find("Max Waiting Queue Size (2)\n") != std::string::npos);
}
