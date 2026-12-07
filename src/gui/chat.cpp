#include "imgui_resources.hpp"
#include "../connection.cpp"
#include "../resources.h"

#include <mutex>

struct ChatWindow
{
private:
    std::string InputBuf;
    std::string addressBuf;
    std::string portBuf;
    std::vector<std::string> Logs;
    bool AutoScroll = true;
    bool ScrollToBottom = false;

    std::thread mThrContext;

    networking::Connection mConnection;
    GLFWwindow* mWindow = nullptr;

public:
    ChatWindow(boost::asio::io_context& aContext, u_short aLocalPort, GLFWwindow* aWindow, bool aIPv6)
    : mConnection(aContext, aLocalPort, aIPv6),
      mWindow(aWindow)
    {
        AddLog("Welcome to p2p Chat!");
        AddLog("listening on port " + std::to_string(mConnection.localPort()));
        AddLog("type the peer address and press Enter to connect");
        addressBuf.clear();
        portBuf = std::to_string(DEFAULT_PORT);

        mThrContext = std::thread([&aContext](){ aContext.run(); });
    }

    ~ChatWindow()
    {
        mThrContext.join();
    }

    void AddLog(const std::string& akLog)
    {
        Logs.push_back(akLog);
    }

    void Draw(const char* title, bool* p_open)
    {
        for (const networking::Incoming& incoming : mConnection.drain()) {
            if (incoming.msg.header.id == MessageType::eStatus) {
                AddLog("* " + incoming.msg.text());
            } else {
                AddLog(incoming.from + ": " + incoming.msg.text());
            }
            ScrollToBottom = true;
        }

        int width, height;
        glfwGetWindowSize(mWindow, &width, &height);

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(width, height));
        if (!ImGui::Begin(title, p_open, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar))
        {
            ImGui::End();
            return;
        }

        if (ImGui::BeginPopup("Options"))
        {
            ImGui::Checkbox("Auto-scroll", &AutoScroll);
            ImGui::EndPopup();
        }
        if (ImGui::Button("Options"))
            ImGui::OpenPopup("Options");

        ImGui::SameLine();
        ImGui::SetNextItemWidth(260.0f);
        const ImGuiInputTextFlags kAddressFlags = ImGuiInputTextFlags_EnterReturnsTrue;
        const bool kAddressSubmitted = ImGui::InputText("Peer", &addressBuf, kAddressFlags);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(80.0f);
        const bool kPortSubmitted = ImGui::InputText("Port", &portBuf, kAddressFlags);

        if (kAddressSubmitted || kPortSubmitted) {
            try {
                const int kPort = std::stoi(portBuf);
                if (kPort <= 0 || kPort > 65535) {
                    AddLog("* port must be 1-65535");
                } else if (addressBuf.empty()) {
                    AddLog("* enter a peer address first");
                } else {
                    mConnection.setPeer(addressBuf, static_cast<u_short>(kPort));
                }
            } catch (const std::exception&) {
                AddLog("* port is not a number");
            }
            ScrollToBottom = true;
        }

        ImGui::Separator();

        const float footer_height_to_reserve = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
        if (ImGui::BeginChild("ScrollingRegion", ImVec2(0, -footer_height_to_reserve), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
        {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 1));
            for (const std::string& log : Logs)
            {
                ImGui::TextUnformatted(log.c_str());
            }

            if (ScrollToBottom || (AutoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()))
                ImGui::SetScrollHereY(1.0f);
            ScrollToBottom = false;

            ImGui::PopStyleVar();
        }
        ImGui::EndChild();
        ImGui::Separator();

        bool reclaim_focus = false;
        const ImGuiInputTextFlags input_text_flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_EscapeClearsAll;
        if (ImGui::InputText("Input", &InputBuf, input_text_flags))
        {
            if (!InputBuf.empty()) {
                Send(InputBuf);
            }
            reclaim_focus = true;
            InputBuf.clear();
        }

        ImGui::SetItemDefaultFocus();
        if (reclaim_focus)
            ImGui::SetKeyboardFocusHere(-1);

        ImGui::End();
    }

    void Send(const std::string& akMsg)
    {
        if (!mConnection.hasPeer()) {
            AddLog("* no peer yet, set the peer address above");
            ScrollToBottom = true;
            return;
        }

        mConnection.sendText(akMsg);
        AddLog("me: " + akMsg);
        ScrollToBottom = true;
    }
};
