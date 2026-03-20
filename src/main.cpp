/* ============================================================================================== **
This is free and unencumbered software released into the public domain.

Anyone is free to copy, modify, publish, use, compile, sell, or distribute this software, either in
source code form or as a compiled binary, for any purpose, commercial or non-commercial, and by any
means.

In jurisdictions that recognize copyright laws, the author or authors of this software dedicate any
and all copyright interest in the software to the public domain. We make this dedication for the
benefit of the public at large and to the detriment of our heirs and successors. We intend this
dedication to be an overt act of relinquishment in perpetuity of all present and future rights to
this software under copyright law.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT
NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

For more information, please refer to <https://unlicense.org/>
** ============================================================================================== */

#include <iostream>
#include <string>
#include <optional>
#include <filesystem>
#include "args.modified.hxx"

using std::string;
using namespace std::filesystem;

void knytt_extract(path file, std::optional<path> target, bool ignorewarnings, bool silent);
void knytt_compress(path dir, std::optional<path> target, bool ignorewarnings, bool silent);

int main(int argc, char **argv)
{
    args::ArgumentParser parser{
        "A simple program to create or extract Knytt Stories bin files.\n",
        "This is free and unencumbered software released into the public domain. "
        "See LICENSE file for details."
    };
    parser.helpParams.helpindent = 28;
    parser.helpParams.usageString = "Usage: ";
    parser.helpParams.showTerminator = false;

    args::Positional<string> file_f{
        parser,
        "INPUT",
        ".knytt.bin file to extract or directory to compress",
        args::Options::Required | args::Options::Single | args::Options::HiddenFromDescription
    };
    args::ValueFlag<string> output_f{
        parser,
        "OUTPUT",
        "Output file or directory",
        {"output"},
        args::Options::Single
    };
    args::Group mode_g{
        parser,
        "Program modes (may only pick one):",
        args::Group::Validators::Xor,
        args::Options::Single
    };
    args::Flag extract_f{
        mode_g,
        "EXTRACT",
        "Extract files out of .knytt.bin archive (default)",
        {'e', "extract"}
    };
    args::Flag compress_f{
        mode_g,
        "COMPRESS",
        "Compress a directory into a .knytt.bin archive",
        {'c', "compress"}
    };
    args::Flag ignorewarnings_f{
        parser,
        "IGNORE_WARNINGS",
        "Ignore warnings",
        {'w', "nowarn"},
        args::Options::None
    };
    args::Flag silent_f{
        parser,
        "SILENT",
        "Run silently (implies -w)",
        {'s', "silent"},
        args::Options::None
    };
    args::HelpFlag help(
        parser,
        "help",
        "Display this help menu",
        {'h', "help"}
    );
    args::Flag version_f{
        parser,
        "VERSION",
        "Print version info and exit",
        {'v', "version"},
        args::Options::KickOut
    };

    try { parser.ParseCLI(argc, argv); }
    catch (const args::Help&) {
        std::cout << parser;
        return 0;
    }
    catch (const args::ParseError& e) {
        std::cerr << e.what() << std::endl;
        std::cerr << "'knyttbin --help' for help" << std::endl;
        return 1;
    }
    catch (args::ValidationError& e)
    {
        std::cerr << e.what() << std::endl;
        std::cerr << "'knyttbin --help' for help" << std::endl;
        return 1;
    }

    if (version_f) {
        std::cout << "knyttbin 1.1" << std::endl;
        return 0;
    }

    try {
        if (compress_f) knytt_compress(
            *file_f,
            output_f ? std::optional<path>{*output_f} : std::nullopt,
            ignorewarnings_f,
            silent_f
        );
        else knytt_extract(
            *file_f,
            output_f ? std::optional<path>{*output_f} : std::nullopt,
            ignorewarnings_f,
            silent_f
        );
    }
    catch (std::runtime_error& err) {
        std::cerr << "FATAL ERROR: " << err.what() << std::endl;
        std::cerr << "aborting" << std::endl;
        return 1;
    }

    return 0;
}
