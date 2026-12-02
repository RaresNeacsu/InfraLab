#pragma once

#include "core/servers/ComputeServer.h"
#include <initializer_list>

inline std::vector<std::unique_ptr<Server>> makeServers(std::initializer_list<ComputeServer> servers)
{
    std::vector<std::unique_ptr<Server>> result;
    result.reserve(servers.size());
    for (const auto& server : servers) {
        result.push_back(server.clone());
    }
    return result;
}
