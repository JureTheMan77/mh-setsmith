//
// An output stream that hands every finished line to a callback, so the window can show what the importer writes.
//

#ifndef MHFU_ASS_DB_LINE_STREAM_H
#define MHFU_ASS_DB_LINE_STREAM_H

#include <functional>
#include <ostream>
#include <streambuf>
#include <string>

namespace importer {
    // a line ends at "\n" or "\r", empty lines are dropped
    class line_buffer : public std::streambuf {
    private:
        std::function<void(const std::string&)> on_line;
        std::string pending;

        void finish_line();

    protected:
        int_type overflow(int_type character) override;
        std::streamsize xsputn(const char* text, std::streamsize count) override;
        // hands over an unfinished line as well
        int sync() override;

    public:
        explicit line_buffer(std::function<void(const std::string&)> on_line);
    };

    class line_stream : public std::ostream {
    private:
        line_buffer buffer;

    public:
        explicit line_stream(std::function<void(const std::string&)> on_line);
    };
}

#endif //MHFU_ASS_DB_LINE_STREAM_H
