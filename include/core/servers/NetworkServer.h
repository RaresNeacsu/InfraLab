#ifndef NETWORK_SERVER_H
#define NETWORK_SERVER_H

#include "core/servers/Server.h"

class NetworkServer : public Server {
public:
    NetworkServer(int id, double processingSpeed, int waitingQueueLimit, int capacity,
                  double bandwidth);
    double getBandwidthBytesPerSecond() const;
    std::unique_ptr<Server> clone() const override;

private:
    double calculateProcessingTime(const Request& request) const override;
    void printDetails(std::ostream& os) const override;

    double bandwidthBytesPerSecond;
};

#endif // NETWORK_SERVER_H
