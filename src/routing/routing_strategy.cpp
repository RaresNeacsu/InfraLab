#include "routing/RoutingStrategy.h"

std::optional<std::size_t> RoutingStrategy::chooseServer(const std::vector<std::unique_ptr<Server>>& servers)
{
    return chooseServerImpl(servers);
}

std::ostream& operator<<(std::ostream& os, const RoutingStrategy& strategy) {
    strategy.print(os);
    return os;
}
