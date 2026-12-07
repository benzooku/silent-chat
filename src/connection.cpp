#pragma once
#include "resources.h"
#include "message.cpp"

#include <chrono>
#include <deque>
#include <mutex>

namespace networking {
using boost::asio::ip::udp;

struct Incoming {
    std::string from;
    Message msg;
};

class Connection {
public:
    Connection(boost::asio::io_context& aIOContext, u_short aLocalPort, bool aIPv6 = false)
    : mIOContext(aIOContext),
      mSocket(aIOContext),
      mResolver(aIOContext),
      mTimer(aIOContext)
    {
        const udp kProtocol = aIPv6 ? udp::v6() : udp::v4();
        mSocket.open(kProtocol);
        // A v6 socket must accept v4-mapped traffic or LAN peers on v4 are
        // unreachable while the app claims to listen.
        if (aIPv6) {
            boost::system::error_code ignored;
            mSocket.set_option(boost::asio::ip::v6_only(false), ignored);
        }
        mSocket.bind(udp::endpoint(kProtocol, aLocalPort));

        receive();
        schedulePing();
    }

    ~Connection() {
        boost::system::error_code ignored;
        mTimer.cancel();
        mSocket.close(ignored);
    }

    // Async so a slow or failing DNS lookup never freezes the GUI thread.
    void setPeer(const std::string& akHost, u_short aPort) {
        const udp kProtocol = mSocket.local_endpoint().protocol();
        mResolver.async_resolve(kProtocol, akHost, std::to_string(aPort),
            [this](const boost::system::error_code& aError, const udp::resolver::results_type& aResults) {
                if (aError || aResults.empty()) {
                    pushStatus("cannot resolve peer: " + aError.message());
                    return;
                }
                {
                    std::lock_guard<std::mutex> lock(mMutex);
                    mPeer = *aResults.begin();
                    mHasPeer = true;
                }
                pushStatus("peer set to " + mPeer.address().to_string() + ":" +
                           std::to_string(mPeer.port()));
            });
    }

    bool hasPeer() {
        std::lock_guard<std::mutex> lock(mMutex);
        return mHasPeer;
    }

    void sendText(const std::string& akText) {
        Message msg;
        msg.setText(akText.substr(0, MAX_MESSAGE_SIZE));
        send(msg);
    }

    // Drains everything received since the last frame.
    std::vector<Incoming> drain() {
        std::lock_guard<std::mutex> lock(mMutex);
        std::vector<Incoming> out(mInbox.begin(), mInbox.end());
        mInbox.clear();
        return out;
    }

    u_short localPort() const {
        return mSocket.local_endpoint().port();
    }

private:
    void send(const Message& akMsg) {
        udp::endpoint peer;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            if (!mHasPeer) {
                return;
            }
            peer = mPeer;
        }
        // The buffer must outlive the async op, so it is shared with the handler.
        auto buffer = std::make_shared<std::vector<uint8_t>>(akMsg.serialize());
        boost::asio::post(mIOContext, [this, buffer, peer]() {
            mSocket.async_send_to(boost::asio::buffer(*buffer), peer,
                [buffer](const boost::system::error_code& aError, std::size_t) {
                    if (aError) {
                        std::cerr << "send failed: " << aError.message() << '\n';
                    }
                });
        });
    }

    void receive() {
        mSocket.async_receive_from(
            boost::asio::buffer(mBuffer), mSender,
            [this](const boost::system::error_code& aError, std::size_t aBytes) {
                if (aError == boost::asio::error::operation_aborted) {
                    return;
                }
                if (aError) {
                    std::cerr << "receive failed: " << aError.message() << '\n';
                } else {
                    Message msg;
                    if (Message::deserialize(mBuffer.data(), aBytes, msg)) {
                        handleReceive(msg);
                    }
                }
                // Re-arm unconditionally. The original stopped receiving after
                // the first error, which is why the app went deaf for good.
                receive();
            });
    }

    void handleReceive(const Message& akMsg) {
        const std::string kFrom = mSender.address().to_string() + ":" +
                                  std::to_string(mSender.port());

        // Adopt an unknown sender as the peer. This is what lets one side sit
        // behind NAT: it dials out to a reachable address, the NAT opens a
        // mapping, and the far end answers to the source it actually saw.
        {
            std::lock_guard<std::mutex> lock(mMutex);
            if (!mHasPeer) {
                mPeer = mSender;
                mHasPeer = true;
            }
        }

        if (akMsg.header.id == MessageType::eStatus) {
            pushStatus("peer " + kFrom + " is alive");
            return;
        }

        std::lock_guard<std::mutex> lock(mMutex);
        mInbox.push_back(Incoming{kFrom, akMsg});
    }

    // Keeps the NAT mapping open and tells the peer we are still here.
    void schedulePing() {
        mTimer.expires_after(std::chrono::seconds(PING_INTERVAL_SECONDS));
        mTimer.async_wait([this](const boost::system::error_code& aError) {
            if (aError) {
                return;
            }
            if (hasPeer()) {
                Message ping;
                ping.header.id = MessageType::eStatus;
                ping.header.session_type = SessionType::eOngoing;
                send(ping);
            }
            schedulePing();
        });
    }

    void pushStatus(const std::string& akText) {
        Message msg;
        msg.header.id = MessageType::eStatus;
        msg.setText(akText);
        msg.header.id = MessageType::eStatus;

        std::lock_guard<std::mutex> lock(mMutex);
        mInbox.push_back(Incoming{"", msg});
    }

    boost::asio::io_context& mIOContext;
    udp::socket mSocket;
    udp::resolver mResolver;
    boost::asio::steady_timer mTimer;
    udp::endpoint mSender;
    std::array<uint8_t, sizeof(Message_Header) + MAX_MESSAGE_SIZE> mBuffer{};

    std::mutex mMutex;
    std::deque<Incoming> mInbox;
    udp::endpoint mPeer;
    bool mHasPeer = false;
};

} // namespace networking
