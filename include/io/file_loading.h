#ifndef FILE_LOADING_H
#define FILE_LOADING_H

#include <fstream>
#include <string>
#include <stdexcept>
#include "core/servers/Server.h"
#include "core/Request.h"
#include <vector>


class fileLoading{
    private:
        static constexpr char defaultRequestsPath[] = "assets/custom/requests_normal.json";
    public:
        static const char* getDefaultRequestsPath() noexcept { return defaultRequestsPath; }
        static std::ifstream loadFromFile(const std::string& filename);
        static std::ofstream saveToFile(const std::string& filename);
        static std::vector<Request> loadRequestsFromFile(std::istream &file);
        static std::vector<std::unique_ptr<Server>> loadServersFromFile(std::istream &file);
};



#endif // FILE_LOADING_H
