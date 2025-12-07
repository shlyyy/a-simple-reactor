#pragma once

#include "connection.h"

namespace reactor {

// Message handler interface (Strategy pattern)
class IMessageHandler {
public:
    virtual ~IMessageHandler() = default;

    // Handle incoming message
    // This method runs in worker thread, so it's safe to call conn->AppendWrite(...) to send response
    virtual void OnMessage(ConnectionPtr conn, const std::vector<char>& data) = 0;

    // Clone handler for use in multiple reactors Returns a new instance of the same handler type
    virtual std::unique_ptr<IMessageHandler> Clone() const = 0;
};

// Example echo handler implementation
class EchoHandler : public IMessageHandler {
public:
    void OnMessage(ConnectionPtr conn, const std::vector<char>& data) override;
    std::unique_ptr<IMessageHandler> Clone() const override;
};

}  // namespace reactor
