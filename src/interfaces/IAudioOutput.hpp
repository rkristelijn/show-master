//
#pragma once
#include <string>

/**
 * @brief Abstract interface for Audio Output.
 * 
 * This interface allows us to swap between real audio drivers (SDL2, PortAudio)
 * and Mocks for unit testing without changing the Core Engine logic.
 */
namespace show_master {

class IAudioOutput {
public:
    virtual ~IAudioOutput() = default;

    /**
     * @brief Starts the audio playback stream.
     * @param buffer Pointer to the raw audio buffer.
     * @param frames Number of frames to play.
     */
    virtual void play_buffer(const float* buffer, size_t frames) = 0;

    /**
     * @brief Controls the volume of the output.
     * @param volume Volume level from 0.0 to 1.0.
     */
    virtual void set_volume(float volume) = 0;

    /**
     * @brief Stops all current playback.
     */
    virtual void stop() = 0;
};

} // namespace show_master
