#ifndef COMPRESSION_SERVER_H
#define COMPRESSION_SERVER_H

#include "core/servers/Server.h"

class CompressionServer : public Server {
public:
    CompressionServer(int id, double processingSpeed, int waitingQueueLimit, int capacity,
                      double bandwidth, double compressionSpeed, double compressedRatio);
    std::unique_ptr<Server> clone() const override;

private:
    double calculateProcessingTime(const Request& request) const override;
    void printDetails(std::ostream& os) const override;

    double bandwidthBytesPerSecond;
    double compressionBytesPerSecond;
    double outputRatio;
};

#endif // COMPRESSION_SERVER_H
