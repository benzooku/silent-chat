#pragma once
#include "resources.h"


namespace networking {


struct Message_Header {
    MessageType id{};
    SessionType session_type{};
    uint32_t size = 0;
};

class Message {
public:
    Message_Header header{};
    std::vector<uint8_t> body;

    size_t size() const
    {
        return body.size();
    }

    void setText(const std::string& akText) {
        header.id = MessageType::eText;
        header.session_type = SessionType::eOngoing;
        body.assign(akText.begin(), akText.end());
        header.size = static_cast<uint32_t>(body.size());
    }

    std::string text() const {
        return std::string(body.begin(), body.end());
    }

    // One datagram per message. Header and body travel together: UDP gives no
    // ordering or delivery guarantee, so splitting them across two datagrams
    // desyncs the stream the first time one is dropped.
    std::vector<uint8_t> serialize() const {
        std::vector<uint8_t> out(sizeof(Message_Header) + body.size());
        std::memcpy(out.data(), &header, sizeof(Message_Header));
        if (!body.empty()) {
            std::memcpy(out.data() + sizeof(Message_Header), body.data(), body.size());
        }
        return out;
    }

    // Returns false on a truncated or oversized datagram, which happens when a
    // stranger's packet lands on the port.
    static bool deserialize(const uint8_t* akData, size_t aLength, Message& aOut) {
        if (aLength < sizeof(Message_Header)) {
            return false;
        }
        std::memcpy(&aOut.header, akData, sizeof(Message_Header));
        const size_t kBodyLength = aLength - sizeof(Message_Header);
        if (aOut.header.size > kBodyLength || aOut.header.size > MAX_MESSAGE_SIZE) {
            return false;
        }
        aOut.body.assign(akData + sizeof(Message_Header),
                         akData + sizeof(Message_Header) + aOut.header.size);
        return true;
    }
};

}
