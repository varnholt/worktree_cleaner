#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

/// \brief what a finished child process printed and how it exited.
struct ProcessResult
{
   int32_t _exit_code = -1;
   std::string _output;
   std::string _errors;

   /// \brief reports whether the process started and exited with code 0.
   bool succeeded() const;

   /// \brief returns the error text, or the output when the process printed no errors.
   std::string message() const;
};

/// \brief runs a program without a console window and collects its output.
/// \param command_line complete command line, program first.
/// \param working_directory directory to run in; empty keeps the current one.
ProcessResult runProcess(const std::wstring& command_line, const std::filesystem::path& working_directory);

/// \brief runs git with the given arguments inside a directory.
/// Repositories owned by another user are accepted, so the scan does not stop at git's ownership check.
ProcessResult runGit(const std::filesystem::path& working_directory, const std::vector<std::wstring>& arguments);

/// \brief runs a command through cmd.exe so .cmd and .ps1 shims such as npm resolve.
ProcessResult runShellCommand(const std::wstring& command);
