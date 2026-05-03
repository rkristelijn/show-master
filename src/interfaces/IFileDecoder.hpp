//
#pragma once
#include <string>
#include <vector>

/**
 * @brief Abstract interface for Audio Decoding.
 * 
 * This allows the system to support multiple formats (MP3, WAV, FLAC)
 * by swapping the decoder implementation.
 */
namespace show_master {

class IFileDecoder {
public:
    virtual ~IFileDecoder() = default;

    /**
     * @brief Decodes a file into a raw float buffer.
     * @param path Path to the audio file.
     * @return A vector containing the decoded audio samples.
     */
    virtual std::vector<float> decode(const std::string& path) = 0;

    /**
     * @brief Returns the format/metadata of the decoded file.
     */
    virtual std::string get_format() const = 0;
};

} // namespace show_master
