// Offline build tool only. Convert reviewed MSI tables plus one cabinet
// into a per-user Windows Installer package. It never installs the product.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <msi.h>
#include <msiquery.h>
#include <msidefs.h>
#include <filesystem>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace {
struct Record {
    MSIHANDLE value{};
    Record() = default;
    Record(const Record &) = delete;
    ~Record() { if (value) MsiCloseHandle(value); }
    operator MSIHANDLE() const { return value; }
};
void require(UINT code, const char *what) {
    if (code == ERROR_SUCCESS) return;
    std::fprintf(stderr, "MSI %lu while writing %s\n", (unsigned long)code, what);
    Record last;
    last.value = MsiGetLastErrorRecord();
    if (last.value) {
        wchar_t text[512]{};
        DWORD n = 512;
        MsiFormatRecordW(0, last, text, &n);
        std::fwprintf(stderr, L"%ls\n", text);
    }
    throw std::runtime_error(what);
}
void embed(MSIHANDLE db, const fs::path &cab) {
    Record rows, pair;
    require(MsiDatabaseOpenViewW(db, L"INSERT INTO \x60_Streams\x60 (\x60Name\x60, \x60" L"Data\x60) VALUES (?, ?)", &rows.value), "open cabinet stream");
    pair.value = MsiCreateRecord(2);
    require(MsiRecordSetStringW(pair, 1, L"Shadow.cab"), "name cabinet");
    require(MsiRecordSetStreamW(pair, 2, cab.c_str()), "read cabinet");
    require(MsiViewExecute(rows, pair), "embed cabinet");
    MsiViewClose(rows);
}
}
int wmain(int argc, wchar_t **argv) {
    if (argc < 5 || (argc - 5) % 2) return 2;
    try {
        const fs::path root(argv[1]), target(argv[2]);
        if (!root.is_absolute() || !target.is_absolute() || fs::exists(target) ||
            !fs::is_regular_file(root / "Shadow.cab") || target.extension() != ".msi")
            throw std::runtime_error("fresh package paths required");
        Record db;
        require(MsiOpenDatabaseW(target.c_str(), MSIDBOPEN_CREATE, &db.value), "create database");
        int count = 0;
        for (const auto &file : fs::directory_iterator(root)) {
            if (file.path().extension() != L".idt") continue;
            require(MsiDatabaseImportW(db, root.c_str(), file.path().filename().c_str()), file.path().filename().string().c_str());
            ++count;
        }
        for (int i = 5; i < argc; i += 2) {
            Record sql, pair;
            require(MsiDatabaseOpenViewW(db, L"UPDATE `File` SET `FileName` = ? WHERE `File` = ?", &sql.value),
                    "file names");
            pair.value = MsiCreateRecord(2);
            require(MsiRecordSetStringW(pair, 1, argv[i + 1]), "file name");
            require(MsiRecordSetStringW(pair, 2, argv[i]), "file key");
            require(MsiViewExecute(sql, pair), "localized file name");
            MsiViewClose(sql);
        }
        embed(db, root / "Shadow.cab");
        {
            Record summary;
            require(MsiGetSummaryInformationW(db, nullptr, 12, &summary.value), "summary");
            const auto text = [&](UINT id, const wchar_t *s) {
                require(MsiSummaryInfoSetPropertyW(summary, id, VT_LPSTR, 0, nullptr, s), "summary text");
            };
            text(PID_TITLE, L"Installation Database");
            text(PID_SUBJECT, argv[4]);
            text(PID_AUTHOR, L"DaSilverFire");
            text(PID_TEMPLATE, L"x64;1033");
            text(PID_REVNUMBER, argv[3]);
            text(PID_APPNAME, L"Shadow Setup");
            require(MsiSummaryInfoSetPropertyW(summary, PID_CODEPAGE, VT_I2, 1252, nullptr, nullptr), "code page");
            require(MsiSummaryInfoSetPropertyW(summary, PID_PAGECOUNT, VT_I4, 500, nullptr, nullptr), "engine");
            // Compressed source, long names, no elevated privileges.
            require(MsiSummaryInfoSetPropertyW(summary, PID_WORDCOUNT, VT_I4, 2 | 8, nullptr, nullptr), "scope");
            require(MsiSummaryInfoPersist(summary), "summary write");
        }
        require(MsiDatabaseCommit(db), "commit");
        std::printf("PASS %d tables, per-user x64 package with embedded cabinet\n", count);
        return 0;
    } catch (const std::exception &issue) {
        std::fprintf(stderr, "FAILED %s\n", issue.what());
        return 1;
    }
}
