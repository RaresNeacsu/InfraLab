#include "errors/ConfigurationError.h"
#include "core/Request.h"
#include <cmath>
#include <stdexcept>
#include "errors/RequestStateError.h"

Request::Request(int id, double arrivalTime, double workUnit, double transferBytes, int maxRetries, double retryDelay)
    : id(id), arrivalTime(arrivalTime), attemptArrivalTime(arrivalTime), workUnit(workUnit), transferBytes(transferBytes),
      maxRetries(maxRetries), retryDelay(retryDelay), state(State::PENDING)
{
    if (id <= 0)
    {
        throw ConfigurationError("ID must be positive.");
    }
    if (arrivalTime < 0.0f || std::isnan(arrivalTime) || std::isinf(arrivalTime))
    {
        throw ConfigurationError("Arrival time must be a valid non-negative double.");
    }
    if (workUnit <= 0.0f || std::isnan(workUnit) || std::isinf(workUnit))
    {
        throw ConfigurationError("Work unit must be a valid positive double.");
    }
    if (maxRetries < 0 || !std::isfinite(retryDelay) || retryDelay < 0.0 ||
        (maxRetries > 0 && retryDelay == 0.0))
    {
        throw ConfigurationError("Retry count must be non-negative and enabled retries need a positive finite delay.");
    }
    if (!std::isfinite(transferBytes) || transferBytes < 0 || std::trunc(transferBytes) != transferBytes)
    {
        throw ConfigurationError("Transfer bytes must be a finite non-negative whole number.");
    }
}

void Request::start(double requestStartTime)
{
    if(requestStartTime < 0.0f || std::isnan(requestStartTime)|| std::isinf(requestStartTime))
    {
        throw ConfigurationError("Start time must be a valid non-negative double.");
    }
    if(state == State::PENDING)
    {
        if(requestStartTime < attemptArrivalTime)
        {
            throw ConfigurationError("Start time cannot be before arrival time.");
        }
        this->startTime = requestStartTime;
        state = State::IN_PROGRESS;
    }
    else
    {
        throw RequestStateError("Request can only be started if it is in PENDING state.");
    }
}
void Request::complete(double requestFinishTime)
{
    if(requestFinishTime < 0.0f || std::isnan(requestFinishTime) || std::isinf(requestFinishTime))
    {
        throw ConfigurationError("Finish time must be a valid non-negative double.");
    }
    if(state == State::IN_PROGRESS)
    {
        if(requestFinishTime <= startTime)
        {
            throw ConfigurationError("Finish time must be after start time.");
        }
        state = State::COMPLETED;
        this->finishTime = requestFinishTime;
    }
    else
    {
        throw RequestStateError("Request can only be completed if it is in IN_PROGRESS state.");
    }
}

void Request::reject()
{
    if(state == State::PENDING)
    {
        state = State::REJECTED;
    }
    else
    {
        throw RequestStateError("Request can only be rejected if it is in PENDING state.");
    }
}

double Request::waitingTime() const
{
    if(state == State::IN_PROGRESS || state == State::COMPLETED)
    {
        return startTime - attemptArrivalTime;
    }
    else
    {
        throw RequestStateError("Waiting time can only be calculated for started requests.");
    }
}

double Request::responseTime() const
{
    if(state == State::COMPLETED)
    {
        return finishTime - arrivalTime;
    }
    else
    {
        throw RequestStateError("Response time can only be calculated for completed requests.");
    }
}

std::ostream& operator<<(std::ostream& os, const Request& request)
{
    os << "Request #" << request.id << " | Arrival: " << request.arrivalTime
       << " s | Work units: " << request.workUnit << " | State: ";
    switch (request.state)
    {
        case Request::State::PENDING:
            os << "PENDING";
            break;
        case Request::State::IN_PROGRESS:
            os << "IN_PROGRESS";
            break;
        case Request::State::COMPLETED:
            os << "COMPLETED";
            break;
        case Request::State::REJECTED:
            os << "REJECTED";
            break;
    }
    if(request.state == Request::State::IN_PROGRESS || request.state == Request::State::COMPLETED)
    {
        os << "\n    Start: " << request.startTime;
    }
    if(request.state == Request::State::COMPLETED)
    {
        os << " s | Finish: " << request.finishTime;
    }
    if(request.state == Request::State::IN_PROGRESS || request.state == Request::State::COMPLETED)
    {
        os << " s | Waiting: " << request.waitingTime();
    }
    if(request.state == Request::State::COMPLETED)
    {
        os << " s | Response: " << request.responseTime();
    }
    if (request.state == Request::State::IN_PROGRESS || request.state == Request::State::COMPLETED)
    {
        os << " s";
    }
    return os;
}
