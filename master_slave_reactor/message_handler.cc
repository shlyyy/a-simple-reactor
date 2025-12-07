#include "message_handler.h"

#include <string>

namespace reactor {

void EchoHandler::OnMessage(ConnectionPtr conn, const std::vector<char>& data) {
    std::string response = "Echo: ";
    response.append(data.begin(), data.end());
    conn->AppendWrite(response.data(), response.size());
}

std::unique_ptr<IMessageHandler> EchoHandler::Clone() const {
    return std::make_unique<EchoHandler>();
}

}  // namespace reactor
