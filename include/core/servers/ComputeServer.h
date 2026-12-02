#ifndef COMPUTE_SERVER_H
#define COMPUTE_SERVER_H
#include "core/servers/Server.h"

class ComputeServer : public Server {
    public:
        ComputeServer(int id, double processingSpeed, int waitingQueueLimit, int capacity);
        ComputeServer(const ComputeServer& other);
        ComputeServer& operator=(const ComputeServer&) = default;
        ~ComputeServer() override = default;
        std::unique_ptr<Server> clone() const override;
    protected:
        double calculateProcessingTime(const Request& request) const override;
    private:
        void printDetails(std::ostream& os) const override;
};

#endif // COMPUTE_SERVER_H
