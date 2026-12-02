#ifndef SERVER_H
#define SERVER_H
#include <queue>
#include <memory>
#include "core/Request.h"
#include <ostream>
#include <vector>
class Server{
    private:
        void removeWaitingRequestQueue();
        void removeRequestActive();
        void addRequestActive(Request waitingRequest,double currentTime);
        double scheduledFinishTime(const Request& request) const;
        static void showRequests(std::ostream& os, const std::queue<Request>& queue);
    public: 
        Server(int id, double processingSpeed, int waitingQueueLimit, int capacity);
        Server(const Server& other);
        virtual ~Server() = default;
        virtual std::unique_ptr<Server> clone() const = 0;
        int getId() const { return id; }
        int getCapacity() const { return capacity; }
        double getProcessingSpeed() const { return processingSpeed; }
        int getWaitingQueueLimit() const { return waitingQueueLimit; }
        int getWaitingQueueSize() const { return waitingRequests.size(); }
        int getActiveQueueSize() const { return activeRequests.size(); }
        int getCompletedQueueSize() const { return completedRequests.size(); }

        bool submitRequest(Request waitingRequest,double currentTime);
        bool canAcceptRequest() const;
        void waitingQueueToActive(double currentTime);
        void completeActiveRequest(double currentTime);
        double nextCompletionTime() const;
        
        Server& operator=(const Server& other);
        friend std::ostream& operator<<(std::ostream& os, const Server& server);

        // Replace the destination with a cumulative snapshot; history is retained.
        void collectCompletedRequests(std::vector<Request>& completedQueue) const;
        void collectRejectedRequests(std::vector<Request>& rejectedQueue) const;
        void collectServerStatistics(int& completedCount, int& rejectedCount, int& totalCount, int& queuePeak) const;
    protected:
        virtual double calculateProcessingTime(const Request& request) const = 0;
    private:
        virtual void printDetails(std::ostream& os) const = 0;
        int id;
        double processingSpeed; //workunits per second
        int waitingQueueLimit; //maximum number of requests that can be in wait simultaneously
        //current number of requests being queued - waitingRequests.size()
        int capacity; //maximum number of requests that can be processed simultaneously
        //current number of requests being processed - activeRequests.size()
        int completedRequestsCount = 0; 
        int rejectedRequestsCount = 0;
        int totalRequestsCount = 0;
        int maxWaitingQueueSize = 0;
        std::queue<Request> waitingRequests; //list of requests being queued
        std::queue<Request> activeRequests; //list of requests being processed
        std::queue<Request> completedRequests; //list of requests that have been completed
        std::queue<Request> rejectedRequests; //list of requests that have been rejected

    };

std::ostream& operator<<(std::ostream& os, const Server& server);
#endif // SERVER_H
