#include "core/Simulation.h"
#include "core/servers/ComputeServer.h"
#include "errors/ConfigurationError.h"
#include "errors/InfraLabError.h"
#include "errors/SimulationTimeError.h"
#include "routing/RoundRobinStrategy.h"

#include <cpp-httplib/httplib.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <future>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <exception>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<double>;
constexpr char loopback[] = "127.0.0.1";
constexpr int queueLimit = 8;

struct Invocation {
    Clock::time_point arrival;
    Clock::time_point start{};
    Clock::time_point finish{};
    bool accepted = false;
};

class HttpWorkload {
public:
    HttpWorkload()
    {
        server.new_task_queue = [] { return new httplib::ThreadPool(queueLimit + 8); };
        server.Get("/work", [this](const httplib::Request&, httplib::Response& response) {
            handle(response);
        });

        port = server.bind_to_any_port(loopback);
        if (port <= 0) {
            throw InfraLabError("Could not bind the benchmark HTTP service to localhost");
        }
        listener = std::jthread([this] { server.listen_after_bind(); });
        server.wait_until_ready();
        if (!server.is_running()) {
            throw InfraLabError("Benchmark HTTP service could not start");
        }
    }

    ~HttpWorkload()
    {
        server.stop();
    }

    std::vector<Invocation> run(int count, double rate)
    {
        {
            const std::lock_guard lock(mutex);
            invocations.clear();
            invocations.reserve(count);
            admitted = 0;
            finished = 0;
            peak = 0;
        }
        std::vector<std::future<void>> clients;
        clients.reserve(count);
        const auto start = Clock::now();
        for (int index = 0; index < count; ++index) {
            std::this_thread::sleep_until(start + std::chrono::duration_cast<Clock::duration>(Seconds(index / rate)));
            clients.push_back(std::async(std::launch::async, [this] {
                httplib::Client client(loopback, port);
                client.set_connection_timeout(5);
                client.set_read_timeout(10);
                const auto result = client.Get("/work");
                if (!result || (result->status != 200 && result->status != 503)) {
                    throw InfraLabError("Benchmark request failed at the HTTP layer");
                }
            }));
        }
        for (auto& client : clients) {
            client.get();
        }
        const std::lock_guard lock(mutex);
        if (std::ssize(invocations) != count) {
            throw InfraLabError("Observed a different number of HTTP requests than scheduled");
        }
        return invocations;
    }

    int queuePeak()
    {
        const std::lock_guard lock(mutex);
        return peak;
    }

private:
    void handle(httplib::Response& response)
    {
        std::unique_lock lock(mutex);
        const auto index = invocations.size();
        invocations.push_back({Clock::now()});
        if (admitted - finished >= queueLimit + 1) {
            response.status = 503;
            return;
        }
        const auto ticket = admitted++;
        peak = std::max(peak, admitted - finished - 1);
        ready.wait(lock, [this, ticket] { return ticket == finished; });
        const auto start = Clock::now();
        lock.unlock();

        // A serial integer workload with an observable result in the HTTP response.
        std::uint64_t checksum = static_cast<std::uint64_t>(ticket) + 1;
        for (int iteration = 0; iteration < 1'000'000; ++iteration) {
            checksum ^= checksum << 13;
            checksum ^= checksum >> 7;
            checksum ^= checksum << 17;
        }

        lock.lock();
        invocations[index].start = start;
        invocations[index].finish = Clock::now();
        invocations[index].accepted = true;
        ++finished;
        lock.unlock();
        ready.notify_all();

        response.status = 200;
        response.set_content(std::to_string(checksum), "text/plain");
    }

    std::mutex mutex;
    std::condition_variable ready;
    std::vector<Invocation> invocations;
    int admitted = 0;
    int finished = 0;
    int peak = 0;
    int port = 0;
    httplib::Server server;
    std::jthread listener;
};

double calibrate(HttpWorkload& workload)
{
    const auto records = workload.run(20, 20.0);
    std::vector<double> durations;
    for (const auto& record : records) {
        if (!record.accepted || workload.queuePeak() != 0) {
            throw ConfigurationError("Calibration traffic queued or was rejected");
        }
        durations.push_back(Seconds(record.finish - record.start).count());
    }
    std::sort(durations.begin(), durations.end());
    const auto middle = durations.size() / 2;
    return (durations[middle - 1] + durations[middle]) / 2.0;
}

void printMetric(std::string_view label, double measured, double simulated)
{
    std::cout << std::left << std::setw(22) << label << std::right
              << std::setw(12) << measured << std::setw(12) << simulated
              << std::setw(12) << simulated - measured << '\n';
}

void compare(HttpWorkload& workload, int count, double rate, double serviceTime)
{
    const auto records = workload.run(count, rate);
    const auto origin = records.front().arrival;
    std::vector<Request> traffic;
    std::vector<Request> completed;
    std::vector<Request> rejected;
    double horizon = 0.0;
    int id = 0;
    for (const auto& record : records) {
        const double arrival = Seconds(record.arrival - origin).count();
        traffic.emplace_back(++id, arrival, serviceTime);
        Request measured = traffic.back();
        horizon = std::max(horizon, arrival + (queueLimit + 1) * serviceTime);
        if (record.accepted) {
            const double finish = Seconds(record.finish - origin).count();
            measured.start(Seconds(record.start - origin).count());
            measured.complete(finish);
            completed.push_back(measured);
            horizon = std::max(horizon, finish);
        } else {
            measured.reject();
            rejected.push_back(measured);
        }
    }
    horizon += serviceTime;

    std::vector<std::unique_ptr<Server>> servers;
    servers.push_back(std::make_unique<ComputeServer>(1, 1.0, queueLimit, 1));
    Simulation simulation(servers, traffic, horizon, std::make_unique<RoundRobinStrategy>());
    auto result = simulation.step();
    while (result == Simulation::StepResult::EventProcessed) {
        result = simulation.step();
    }
    if (result != Simulation::StepResult::Completed) {
        throw SimulationTimeError("Simulation did not drain before the observation window ended");
    }

    const SimulationReport measured(completed, rejected);
    const auto simulated = simulation.collectReport();
    std::cout << "\nScheduled: " << rate << " req/s | Observation window: " << horizon << " s\n"
              << std::left << std::setw(22) << "Metric" << std::right
              << std::setw(12) << "HTTP" << std::setw(12) << "InfraLab" << std::setw(12) << "Difference" << '\n';
    printMetric("Completed/s", measured.getCompletedRequestsCount() / horizon,
                simulated.getCompletedRequestsCount() / horizon);
    printMetric("Rejected (%)", 100.0 * measured.getRejectedRequestsCount() / count,
                100.0 * simulated.getRejectedRequestsCount() / count);
    const auto httpTiming = measured.responsePercentiles().value();
    const auto simulationTiming = simulated.responsePercentiles().value();
    printMetric("Response p50 (ms)", 1000.0 * httpTiming[0], 1000.0 * simulationTiming[0]);
    printMetric("Response p95 (ms)", 1000.0 * httpTiming[1], 1000.0 * simulationTiming[1]);
    printMetric("Peak queue", workload.queuePeak(), simulated.getServerReports().front().getMaxWaitingQueueSize());
}

int readCount(std::string_view text, int minimum, int maximum)
{
    int value = 0;
    const auto end = text.data() + text.size();
    const auto [parsed, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || parsed != end || value < minimum || value > maximum) {
        throw ConfigurationError("Requests must be an integer from 20 to 500 and runs from 1 to 30");
    }
    return value;
}
}

int main(int argc, char** argv)
{
    try {
        if (argc > 3) {
            throw ConfigurationError("Usage: infralab_benchmark [requests-per-scenario] [runs]");
        }
        const int count = argc > 1 ? readCount(argv[1], 20, 500) : 120;
        const int runs = argc > 2 ? readCount(argv[2], 1, 30) : 3;
        HttpWorkload workload;
        const double serviceTime = calibrate(workload);
        std::cout << std::fixed << std::setprecision(2)
                  << "Median service time: " << 1000.0 * serviceTime << " ms\n";
        for (int run = 1; run <= runs; ++run) {
            std::cout << "\nRun " << run << '\n';
            for (const double load : {0.50, 0.95, 1.50}) {
                compare(workload, count, load / serviceTime, serviceTime);
            }
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Benchmark error: " << error.what() << '\n';
        return 1;
    }
}
