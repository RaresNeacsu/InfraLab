#include "errors/ConfigurationError.h"
#include "errors/FileError.h"
#include "errors/InfraLabError.h"
#include "routing/RoundRobinStrategy.h"
#include "routing/LeastLoadedStrategy.h"
#include "routing/FastestServerStrategy.h"
#include <memory>
#include <optional>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include "core/Simulation.h"
#include "io/file_loading.h"

int compareConfigurations(const std::string& firstPath, const std::string& secondPath,
                          const std::string& requestsPath, bool retryEnabled);

int main(int argc, char** argv) {
    std::vector<std::string> arguments;
    bool retryEnabled = false;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--retry") {
            retryEnabled = true;
        } else {
            arguments.push_back(argument);
        }
    }

    if (!arguments.empty() && arguments.front() == "--compare") {
        if (arguments.size() < 3 || arguments.size() > 4) {
            std::cerr << "Usage: oop_main --compare serversA.json serversB.json [requests.json] [--retry]\n";
            return 1;
        }
        return compareConfigurations(arguments[1], arguments[2],
                                     arguments.size() == 4 ? arguments[3] : fileLoading::getDefaultRequestsPath(),
                                     retryEnabled);
    }
    if (arguments.size() > 2) {
        std::cerr << "Usage: oop_main [requests.json] [round-robin|least-loaded|fastest] [--retry]\n";
        return 1;
    }

    const std::string strategyName = arguments.size() == 2 ? arguments[1] : "round-robin";
    std::unique_ptr<RoutingStrategy> strategy;
    std::vector<std::unique_ptr<Server>> servers;
    std::vector<Request> requests;
    try {
        if (strategyName == "round-robin") strategy = std::make_unique<RoundRobinStrategy>();
        else if (strategyName == "least-loaded") strategy = std::make_unique<LeastLoadedStrategy>();
        else if (strategyName == "fastest") strategy = std::make_unique<FastestServerStrategy>();
        else throw ConfigurationError("Unknown strategy: " + strategyName);
        std::ifstream serversFile = fileLoading::loadFromFile("assets/custom/servers.json");
        std::ifstream requestsFile = fileLoading::loadFromFile(arguments.empty() ? fileLoading::getDefaultRequestsPath() : arguments.front());

        servers = fileLoading::loadServersFromFile(serversFile);
        requests = fileLoading::loadRequestsFromFile(requestsFile);
    } catch (const FileError& e) {
        std::cerr << "File error: " << e.what() << '\n';
        return 1;
    } catch (const InfraLabError& e) {
        std::cerr << "InfraLab error: " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error loading simulation: " << e.what() << '\n';
        return 1;
    }

    std::cout << "InfraLab - Infrastructure Simulation\n====================================\n\nLoaded " << servers.size() << " servers and " << requests.size() << " requests." << std::endl;

    std::cout << "\nServers:" << std::endl;
    for (const auto& server : servers) {
        std::cout << *server << std::endl;
    }
    std::cout << "\nRequests:" << std::endl;
    for (const auto& request : requests) {
        std::cout << request << std::endl;
    }

    std::cout << "\nInput time limit for the simulation (in seconds): ";
    float timeLimit = 0.0f;
    if(!(std::cin >> timeLimit)){
        std::cerr << "InfraLab error: Invalid input for time limit. Please enter a valid number.\n";
        return 1;
    }


    std::cout << "\n\nRunning simulation (time limit: " << timeLimit << " s)...\n";

    std::optional<SimulationReport> simulationReport;
    Simulation::StepResult result;
    try {
        Simulation simulation(servers, requests, timeLimit, std::move(strategy), retryEnabled);

        do {
            result = simulation.step();
            std::cout<<std::endl<<simulation<<std::endl;
        } while (result == Simulation::StepResult::EventProcessed);

        simulationReport.emplace(simulation.collectReport());
    } catch (const InfraLabError& e) {
        std::cerr << "InfraLab error: " << e.what() << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error running simulation: " << e.what() << '\n';
        return 1;
    }

    if(result == Simulation::StepResult::TimeLimitReached) {
        std::cout << "Simulation stopped due to time limit." << std::endl;
    } else if(result == Simulation::StepResult::Completed) {
        std::cout << "Simulation completed all events." << std::endl;
    }

    const auto& report = *simulationReport;
    try {
        std::ofstream reportFile = fileLoading::saveToFile("assets/simulation_report.txt");
        if (!reportFile) {
            throw FileError("Failed to create simulation report file.");
        }
        reportFile << report;
        reportFile<< "Unfinished requests - " <<requests.size() - report.getCompletedRequestsCount() - report.getRejectedRequestsCount() <<"/" << requests.size() << " " << std::endl;
        if(requests.size() - report.getCompletedRequestsCount() - report.getRejectedRequestsCount() > 0){
            for(const auto& request : requests){
                bool completed = false;
                for (const auto& completedRequest : report.getCompletedRequests()) {
                    if (completedRequest.getId() == request.getId()) {
                        completed = true;
                        break;
                    }
                }

                bool rejected = false;
                for (const auto& rejectedRequest : report.getRejectedRequests()) {
                    if (rejectedRequest.getId() == request.getId()) {
                        rejected = true;
                        break;
                    }
                }
                if(!completed && !rejected){
                    reportFile << "Request ID: " << request.getId() << std::endl;
                }
            }
            reportFile << std::endl;
        }
        reportFile.close();
        if(!reportFile) {
            throw FileError("Failed to write simulation report to file.");
        }

        std::cout << "Simulation report saved to assets/simulation_report.txt" << std::endl;
    } catch (const FileError& e) {
        std::cerr << "File error: " << e.what() << std::endl;
        return 1;
    } catch (const InfraLabError& e) {
        std::cerr << "InfraLab error: " << e.what() << std::endl;
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}
