#include "processrunner.h"

#include <windows.h>

#include <memory>
#include <thread>

#include "pathutils.h"

namespace
{
struct HandleCloser
{
   void operator()(HANDLE handle) const
   {
      if ((handle != nullptr) && (handle != INVALID_HANDLE_VALUE))
      {
         CloseHandle(handle);
      }
   }
};

using UniqueHandle = std::unique_ptr<void, HandleCloser>;

std::string readPipe(HANDLE pipe)
{
   constexpr auto chunk_size = 4096u;
   std::string text;
   char buffer[chunk_size];
   DWORD bytes_read = 0;
   while (ReadFile(pipe, buffer, chunk_size, &bytes_read, nullptr) && (bytes_read > 0))
   {
      text.append(buffer, bytes_read);
   }
   return text;
}

// follows the quoting rules of CommandLineToArgvW
std::wstring quoteArgument(const std::wstring& argument)
{
   if (!argument.empty() && (argument.find_first_of(L" \t\"") == std::wstring::npos))
   {
      return argument;
   }

   std::wstring quoted = L"\"";
   size_t backslashes = 0;
   for (const auto character : argument)
   {
      if (character == L'\\')
      {
         ++backslashes;
         continue;
      }

      if (character == L'"')
      {
         quoted.append((backslashes * 2) + 1, L'\\');
      }
      else
      {
         quoted.append(backslashes, L'\\');
      }

      backslashes = 0;
      quoted.push_back(character);
   }

   quoted.append(backslashes * 2, L'\\');
   quoted.push_back(L'"');
   return quoted;
}
}  // namespace

bool ProcessResult::succeeded() const
{
   return _exit_code == 0;
}

std::string ProcessResult::message() const
{
   const auto errors = PathUtils::trim(_errors);
   return errors.empty() ? PathUtils::trim(_output) : errors;
}

ProcessResult runProcess(const std::wstring& command_line, const std::filesystem::path& working_directory)
{
   ProcessResult result;

   SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
   HANDLE output_read_raw = nullptr;
   HANDLE output_write_raw = nullptr;
   HANDLE error_read_raw = nullptr;
   HANDLE error_write_raw = nullptr;
   if (!CreatePipe(&output_read_raw, &output_write_raw, &inheritable, 0))
   {
      result._errors = "could not create an output pipe";
      return result;
   }

   UniqueHandle output_read{output_read_raw};
   UniqueHandle output_write{output_write_raw};
   if (!CreatePipe(&error_read_raw, &error_write_raw, &inheritable, 0))
   {
      result._errors = "could not create an error pipe";
      return result;
   }

   UniqueHandle error_read{error_read_raw};
   UniqueHandle error_write{error_write_raw};
   UniqueHandle null_input{
      CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)
   };

   SetHandleInformation(output_read.get(), HANDLE_FLAG_INHERIT, 0);
   SetHandleInformation(error_read.get(), HANDLE_FLAG_INHERIT, 0);

   STARTUPINFOW startup{};
   startup.cb = sizeof(startup);
   startup.dwFlags = STARTF_USESTDHANDLES;
   startup.hStdInput = null_input.get();
   startup.hStdOutput = output_write.get();
   startup.hStdError = error_write.get();

   auto mutable_command_line = command_line;
   PROCESS_INFORMATION process{};
   const auto started = CreateProcessW(
      nullptr,
      mutable_command_line.data(),
      nullptr,
      nullptr,
      TRUE,
      CREATE_NO_WINDOW,
      nullptr,
      working_directory.empty() ? nullptr : working_directory.c_str(),
      &startup,
      &process
   );

   // the child owns its copies now; closing ours lets the reads end when the child exits
   output_write.reset();
   error_write.reset();
   null_input.reset();

   if (!started)
   {
      result._errors = "could not start: " + PathUtils::toUtf8(command_line);
      return result;
   }

   UniqueHandle process_handle{process.hProcess};
   UniqueHandle thread_handle{process.hThread};

   std::jthread error_reader([&result, &error_read]() { result._errors = readPipe(error_read.get()); });
   result._output = readPipe(output_read.get());
   error_reader.join();

   WaitForSingleObject(process_handle.get(), INFINITE);
   DWORD exit_code = 0;
   GetExitCodeProcess(process_handle.get(), &exit_code);
   result._exit_code = static_cast<int32_t>(exit_code);
   return result;
}

ProcessResult runGit(const std::filesystem::path& working_directory, const std::vector<std::wstring>& arguments)
{
   std::wstring command_line = L"git -c safe.directory=* -c core.quotepath=off";
   for (const auto& argument : arguments)
   {
      command_line += L" " + quoteArgument(argument);
   }

   return runProcess(command_line, working_directory);
}

ProcessResult runShellCommand(const std::wstring& command)
{
   return runProcess(L"cmd.exe /d /s /c \"" + command + L"\"", {});
}
