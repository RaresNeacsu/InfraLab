#ifndef DATABASE_SERVER_H
#define DATABASE_SERVER_H
#include "core/servers/Server.h"

class DatabaseServer : public Server {
    public:
        DatabaseServer(int id, double processingSpeed, int waitingQueueLimit, int capacity, double accessTimeValue);
        DatabaseServer(const DatabaseServer& other);
        DatabaseServer& operator=(const DatabaseServer&) = default;
        ~DatabaseServer() override = default;
        double getAccessTime() const;
        std::unique_ptr<Server> clone() const override;
    protected:
        double calculateProcessingTime(const Request& request) const override;
    private:
        void printDetails(std::ostream& os) const override;
        double accessTime = 0.0; 
};

#endif // DATABASE_SERVER_H
