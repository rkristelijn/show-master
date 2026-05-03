//
#include "interfaces/IAudioOutput.hpp"
#include <iostream>
#include <vector>

namespace show_master {
namespace mocks {

class MockAudioOutput : public IAudioOutput {
public:
    void play_buffer(const float* /*buffer*/, size_t frames) override {
        std::cout << "[MockAudioOutput] Playing " << frames << " samples." << std::endl;
    }
    void set_volume(float volume) override {
        std::cout << "[MockAudioOutput] Volume set to " << volume << std::endl;
    }
    void stop() override {
        std::cout << "[MockAudioOutput] Stop signal received." << std::endl;
    }
};

class MockDecoder : public IFileDecoder {
public:
    std::vector<float> decode(const std::string& path) override {
        std::cout << "[MockDecoder] Decoding " << path << " (Simulated)" << "" << std::endl;
        return { 0.1f, 0.2f, 0.3f }; // Return dummy data
    }
    std::string get_format() const override { return "mock_format"; }
};

} // namespace mocks
} // namespace show_master
