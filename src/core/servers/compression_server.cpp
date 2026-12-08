#include "core/servers/CompressionServer.h"
#include "errors/ConfigurationError.h"

#include <cmath>

CompressionServer::CompressionServer(int id, double processingSpeed, int waitingQueueLimit, int capacity,
                                     double bandwidth, double compressionSpeed, double compressedRatio)
    : Server(id, processingSpeed, waitingQueueLimit, capacity),
      bandwidthBytesPerSecond(bandwidth), compressionBytesPerSecond(compressionSpeed),
      outputRatio(compressedRatio)
{
    if (!std::isfinite(bandwidth) || bandwidth <= 0.0 ||
        !std::isfinite(compressionSpeed) || compressionSpeed <= 0.0) {
        throw ConfigurationError("Bandwidth and compression speed must be finite and positive.");
    }
    if (!std::isfinite(outputRatio) || outputRatio <= 0.0 || outputRatio > 1.0) {
        throw ConfigurationError("Compression ratio must be in (0, 1].");
    }
}

std::unique_ptr<Server> CompressionServer::clone() const
{
    return std::make_unique<CompressionServer>(*this);
}

double CompressionServer::calculateProcessingTime(const Request& request) const
{
    const double inputBytes = request.getTransferBytes();
    const double processingTime = request.getWorkUnit() / getProcessingSpeed();
    const double compressionTime = inputBytes / compressionBytesPerSecond;
    const double transferTime = inputBytes * outputRatio / bandwidthBytesPerSecond;
    return processingTime + compressionTime + transferTime;
}

void CompressionServer::printDetails(std::ostream& os) const
{
    os << "Type: compression | Bandwidth: " << bandwidthBytesPerSecond
       << " bytes/s | Compression speed: " << compressionBytesPerSecond
       << " bytes/s | Compressed/input size ratio: " << outputRatio << '\n';
}
