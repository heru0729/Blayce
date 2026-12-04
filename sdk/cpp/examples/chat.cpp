#include "nexus/sdk/client.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv)
{
    const std::string base_url =
        argc > 1 ? argv[1] : "http://127.0.0.1:8080";
    const std::string api_key = argc > 2 ? argv[2] : "";
    const std::string prompt =
        argc > 3 ? argv[3] : "Hello from the NEXUS C++ SDK";
    try {
        nexus::sdk::Client client(base_url, api_key);
        const auto health = client.health();
        std::cout << "health: "
                  << health.find("status")->string << '\n';
        nexus::sdk::ChatMessage message;
        message.role = "user";
        message.content = prompt;
        nexus::sdk::ChatOptions options;
        options.max_tokens = 128;
        const auto result = client.chat({message}, options);
        std::cout << "assistant: " << result.content << '\n';
        return 0;
    } catch (const nexus::sdk::NexusError& error) {
        std::cerr << "NEXUS error " << error.status() << ": "
                  << error.what() << '\n';
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 1;
    }
}
