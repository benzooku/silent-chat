// Headless proof that two Connection instances exchange text over loopback.
// Exercises the same code path the GUI uses: setPeer + sendText + drain.
#include "../src/connection.hpp"

#include <cassert>
#include <iostream>

int main() {
    boost::asio::io_context ioA, ioB;

    networking::Connection a(ioA, 51111);
    networking::Connection b(ioB, 51112);

    std::thread tA([&]{ ioA.run(); });
    std::thread tB([&]{ ioB.run(); });

    // Give the sockets a moment to bind and arm their receive.
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    a.setPeer("127.0.0.1", 51112);
    b.setPeer("127.0.0.1", 51111);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    if (!a.hasPeer() || !b.hasPeer()) {
        std::cerr << "FAIL: peers were not resolved\n";
        return 1;
    }

    a.sendText("hello from A");
    b.sendText("hello from B");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    const std::vector<networking::Incoming> fromB = a.drain();
    const std::vector<networking::Incoming> fromA = b.drain();

    bool gotAtA = false, gotAtB = false;
    for (const auto& in : fromB) {
        std::cout << "A received from " << in.from << ": " << in.msg.text() << "\n";
        if (in.msg.text() == "hello from B") gotAtA = true;
    }
    for (const auto& in : fromA) {
        std::cout << "B received from " << in.from << ": " << in.msg.text() << "\n";
        if (in.msg.text() == "hello from A") gotAtB = true;
    }

    // A long message, to prove the framing survives a full-size body.
    const std::string kLong(900, 'x');
    a.sendText(kLong);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    bool gotLong = false;
    for (const auto& in : b.drain()) {
        if (in.msg.text() == kLong) {
            gotLong = true;
            std::cout << "B received long message of " << in.msg.text().size() << " bytes\n";
        }
    }

    // Unknown sender must be adopted, not dropped: that is the NAT path.
    boost::asio::io_context ioC;
    networking::Connection c(ioC, 51113);
    std::thread tC([&]{ ioC.run(); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    boost::asio::io_context ioD;
    networking::Connection d(ioD, 51114);
    std::thread tD([&]{ ioD.run(); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    // D knows C. C knows nobody.
    d.setPeer("127.0.0.1", 51113);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    d.sendText("unsolicited hello");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));

    bool adopted = false;
    for (const auto& in : c.drain()) {
        std::cout << "C received from " << in.from << ": " << in.msg.text() << "\n";
        if (in.msg.text() == "unsolicited hello") adopted = true;
    }
    const bool cLearnedPeer = c.hasPeer();

    ioA.stop(); ioB.stop(); ioC.stop(); ioD.stop();
    tA.join(); tB.join(); tC.join(); tD.join();

    const bool ok = gotAtA && gotAtB && gotLong && adopted && cLearnedPeer;
    std::cout << (ok ? "ALL PASS" : "FAIL") << "\n";
    return ok ? 0 : 1;
}
