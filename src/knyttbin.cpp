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


#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <iostream>
#include <optional>
#include <fstream>
#include <sstream>
#include <array>
#include <vector>
#include <algorithm>
#include <cinttypes>

using std::string;
using std::vector;
using std::runtime_error;
using namespace std::filesystem;

// Maximum filename length for NTFS. If we read a filename longer than this, then clearly something
// has gone wrong.
constexpr size_t MAX_FILENAME_LENGTH{ 255 };

const string FORMATTING_WARNING {
    "possible ill-formatted file, continuing might result in garbage output."
};

// Depending on the provided flags, issues a warning to user
void warn(const string& what, bool ignorewarnings, bool silent) {
    if (silent) return;
    std::ostream& stream{ ignorewarnings ? std::cerr : std::cout };
    stream << "WARNING: " << what << std::endl;
    if (!ignorewarnings) {
        stream << "Do you wish to continue? (Y/n)" << std::endl;
        char response{ static_cast<char>(std::cin.get()) };
        if (response == 'y' || response == 'Y') {
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        } else {
            throw runtime_error{ what };
        }
    }
}

// Check for the "NF" magic number at the current position in the stream
void check_magic(std::istream& ifs, bool ignorewarnings, bool silent)
{
    const char magic1{ static_cast<char>(ifs.get()) };
    const char magic2{ static_cast<char>(ifs.get()) };
    if (magic1 != 'N' || magic2 != 'F') {
        warn(FORMATTING_WARNING, ignorewarnings, silent);
    }
}

// Read a file path from the stream and apprend it to root
path extract_file_path(std::istream& ifs, const path& root)
{
    string buf;
    std::getline(ifs, buf, '\0');
    std::istringstream iss{ buf };
    path result { root };
    while (!iss.eof())  {
        getline(iss, buf, '\\');
        if (buf.size() < 1 || buf.size() > MAX_FILENAME_LENGTH)
            throw runtime_error("Bad archive name.");
        result.append(buf);
    }
    return result;
}

// Read a 32-bit unsigned integer from the stream, in little-endian.
uint32_t extract_file_size(std::istream& ifs)
{
    uint32_t result{ 0 };
    for (size_t ii{ 0 }; ii < 4; ++ii) {
        result += static_cast<uint32_t>(ifs.get()) << 8*ii;
    }
    return result;
}

// Write a 32-bit unsigned integer into the stream, in little-endian.
void write_file_size(std::ostream& ofs, uint32_t num)
{
    for (size_t ii{ 0 }; ii < 4; ++ii) {
        ofs.put(static_cast<uint8_t>(num & 0xFF));
        num >>= 8;
    }
}
    

void knytt_extract(path file, std::optional<path> target, bool ignorewarnings, bool silent)
{
    if (!is_regular_file(file))
        throw runtime_error{file.string() + ": doesn't exist or is not a file"};

    std::ifstream ifs;
    ifs.open(file);
    if (!ifs.is_open()) throw runtime_error{file.string() + ": couldn't open file"};

    if (target) {
        if (exists(*target)) {
            if (!is_directory(*target))
                throw runtime_error(target->string() + ": is not a directory");
        } else if (!create_directories(*target)) {
            throw runtime_error("failed to create directory " + target->string());
        }
    }

    if (!silent) std::cout << "archive " << file << std::endl;
    
    // Check for "NF" at beginning of file
    check_magic(ifs, ignorewarnings, silent);

    // Read the archive's name
    string archiveName;
    std::getline(ifs, archiveName, '\0');
    if (archiveName.size() < 1 || archiveName.size() > MAX_FILENAME_LENGTH)
        throw runtime_error("Bad archive name.");
    
    // Create a new directory for the archive if the user hasn't supplied us an alternative target
    if (!target) {
        target.emplace(file.parent_path().append(archiveName));
        if (!is_directory(*target))
            if (!create_directories(*target))
                throw runtime_error("failed to create directory " + target->string());
    }

    // After the archive name we have some 32-bit field. When reading individual files this field
    // contains the filesize, but for the archive itself that number is a mystery. From the archives
    // I examined, it's always non-zero. You'd think it's the file count, and it does tend to be
    // higher for bigger archives, but no, it's not as simple as that. Either way, it's not required
    // to read the archive; altering the field and even zeroing it out completely doesn't hamper
    // Knytt Stories's ability to extract from the archive. So we simply ignore it.
    ifs.ignore(4);

    // Repeat the pattern from above until we run out of files to extract
    while (ifs.peek() != EOF) {
        // Check for the "NF" at the beginning of every entry.
        check_magic(ifs, ignorewarnings, silent);

        // Get file path
        auto filepath{ extract_file_path(ifs, *target) };

        // Get file size
        auto filesize{ extract_file_size(ifs) };

        // Create the directory where the file should go, as needed
        auto parentpath{ filepath.parent_path() };
        if (!is_directory(parentpath))
            if (!create_directories(filepath.parent_path()))
                throw runtime_error("failed to create directory " + parentpath.string());

        // Open file for writing
        std::ofstream ofs;
        ofs.open(filepath);
        if (!ofs.is_open()) throw runtime_error("couldn't write to " + filepath.string());

        if (!silent) std::cout << "extracting " << filepath << std::endl;

        // Do the actual copying
        static std::vector<char> buffer;
        if (buffer.capacity() < filesize) buffer.reserve(filesize);
        ifs.read(buffer.data(), filesize);
        ofs.write(buffer.data(), filesize);

        // Close the output file
        ofs.close();
    }

    if (!silent) std::cout << "done" << std::endl;
}


// There really no compression involved but that's how the level editor calls it...
void knytt_compress(path dir, std::optional<path> target, bool ignorewarnings, bool silent)
{
    if (!is_directory(dir)) throw runtime_error(dir.string() + ": is not a directory");
    const auto archiveName{ dir.filename().string() };
    if (!target) target.emplace(dir.string() + ".knytt.bin");

    std::vector<path> filepaths;
    for (auto& f : recursive_directory_iterator(dir, directory_options::follow_directory_symlink)) {
        if (f.is_regular_file()) {
            filepaths.push_back(f);
        }
    }

    if (!silent) std::cout << "archive " << archiveName << std::endl
                           << "found " << filepaths.size() << " files" << std::endl;

    std::ofstream ofs;
    ofs.open(*target);
    if (!ofs.is_open()) throw runtime_error("couldn't write to " + target->string());

    // Write "NF" magic at the beginning of the file
    ofs << 'N' << 'F';

    // Write the archive name
    ofs << archiveName << '\0';

    // Write the amount of files we have. As stated in the comment in knytt_extract(), I don't know
    // what the actual meaning of this 4-byte field is. I'll just assume it's *meant* to hold the
    // file count, and the fact it apparently does not is a bug.
    write_file_size(ofs, filepaths.size());

    for (const auto& filepath : filepaths) {
        // Open file for reading
        std::ifstream ifs;
        ifs.open(filepath);
        if (!ifs.is_open()) throw runtime_error("couldn't write to " + filepath.string());

        // Write "NF" magic
        ofs << 'N' << 'F';

        // Write the file name
        std::string filestr{ relative(filepath, dir).string() };
        std::replace(filestr.begin(), filestr.end(), '/', '\\');
        ofs << filestr << '\0';

        // Write the file size
        size_t filesize{ file_size(filepath) };
        write_file_size(ofs, filesize);

        if (!silent) std::cout << "copying " << filestr
                               << "(" << filesize << " bytes)" << std::endl;

        // Copy the contents
        static std::vector<char> buffer;
        if (buffer.capacity() < filesize) buffer.reserve(filesize);
        ifs.read(buffer.data(), filesize);
        ofs.write(buffer.data(), filesize);
    }

    // Close the output file
    ofs.close();

    if (!silent) std::cout << "done" << std::endl;
}
