#include "pch.h"
#include "McpPipe.h"

#include <sddl.h>
#include <algorithm>
#include <atomic>
#include <cwctype>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

#pragma comment(lib, "advapi32.lib")

namespace paint
{
namespace mcp
{
namespace
{
constexpr DWORD CallLimit = 4000;
constexpr DWORD UiLimit = 2200;
constexpr DWORD InitialReadLimit = 2000;
static_assert(std::is_trivially_copyable<Command>::value && std::is_trivially_copyable<Reply>::value,
    "IPC messages must not contain owned resources");

class Handle
{
public:
    explicit Handle(HANDLE handle = nullptr) noexcept : m_handle(handle) {}
    ~Handle() { if (Good()) ::CloseHandle(m_handle); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    bool Good() const noexcept { return m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE; }
    HANDLE Get() const noexcept { return m_handle; }

private:
    HANDLE m_handle;
};

struct LocalFreeDeleter
{
    void operator()(void* p) const noexcept { ::LocalFree(p); }
};

std::wstring LogonSid()
{
    HANDLE rawToken = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &rawToken))
        return {};
    const Handle token(rawToken);
    DWORD size = 0;
    ::GetTokenInformation(token.Get(), TokenLogonSid, nullptr, 0, &size);
    if (size == 0)
        return {};
    std::vector<unsigned char> storage(size);
    if (!::GetTokenInformation(token.Get(), TokenLogonSid, storage.data(), size, &size))
        return {};
    const auto groups = reinterpret_cast<const TOKEN_GROUPS*>(storage.data());
    LPWSTR value = nullptr;
    if (groups->GroupCount != 1 || !::ConvertSidToStringSidW(groups->Groups[0].Sid, &value))
        return {};
    const std::unique_ptr<wchar_t, LocalFreeDeleter> guard(value);
    return value;
}

std::wstring PipeName(const std::wstring& sid)
{
    return L"\\\\.\\pipe\\MyPaint.I5." + sid;
}

DWORD Remaining(std::uint64_t deadline) noexcept
{
    if (deadline == 0)
        return INFINITE;
    const auto now = ::GetTickCount64();
    return deadline > now ? static_cast<DWORD>(deadline - now) : 0;
}

DWORD Wait(HANDLE object, HANDLE stop, std::uint64_t deadline) noexcept
{
    if (stop == nullptr)
        return ::WaitForSingleObject(object, Remaining(deadline));
    // Cancellation takes priority if both events are already signalled.
    const HANDLE handles[] = {stop, object};
    const DWORD result = ::WaitForMultipleObjects(2, handles, FALSE, Remaining(deadline));
    if (result == WAIT_OBJECT_0)
        return WAIT_FAILED;
    return result == WAIT_OBJECT_0 + 1 ? WAIT_OBJECT_0 : result;
}

template<class Start>
bool Io(HANDLE pipe, HANDLE stop, std::uint64_t deadline, DWORD* transferred, Start start,
    DWORD* failure = nullptr) noexcept
{
    const Handle completed(::CreateEventW(nullptr, TRUE, FALSE, nullptr));
    if (!completed.Good())
        return false;

    OVERLAPPED operation{};
    operation.hEvent = completed.Get();
    if (!start(&operation))
    {
        const DWORD error = ::GetLastError();
        if (error == ERROR_PIPE_CONNECTED && transferred == nullptr)
            return true;
        if (error != ERROR_IO_PENDING)
        {
            if (failure != nullptr)
                *failure = error;
            return false;
        }
        if (Wait(completed.Get(), stop, deadline) != WAIT_OBJECT_0)
        {
            ::CancelIoEx(pipe, &operation);
            DWORD ignored = 0;
            // The OVERLAPPED and its buffers stay alive until cancellation finishes.
            ::GetOverlappedResult(pipe, &operation, &ignored, TRUE);
            return false;
        }
    }
    DWORD bytes = 0;
    if (!::GetOverlappedResult(pipe, &operation, &bytes, FALSE))
    {
        if (failure != nullptr)
            *failure = ::GetLastError();
        return false;
    }
    if (transferred != nullptr)
        *transferred = bytes;
    return true;
}

bool Read(HANDLE pipe, HANDLE stop, std::uint64_t deadline, void* data, DWORD size) noexcept
{
    DWORD bytes = 0;
    return Io(pipe, stop, deadline, &bytes, [&](OVERLAPPED* op) {
        return ::ReadFile(pipe, data, size, nullptr, op) != FALSE;
    }) && bytes == size;
}

bool Write(HANDLE pipe, HANDLE stop, std::uint64_t deadline, const void* data, DWORD size) noexcept
{
    DWORD bytes = 0;
    return Io(pipe, stop, deadline, &bytes, [&](OVERLAPPED* op) {
        return ::WriteFile(pipe, data, size, nullptr, op) != FALSE;
    }) && bytes == size;
}

Reply Failure(Status status) noexcept
{
    Reply reply;
    reply.status = status;
    return reply;
}

void CleanLabel(wchar_t (&text)[MaxLabel]) noexcept
{
    text[MaxLabel - 1] = L'\0';
    for (auto p = text; *p != L'\0'; ++p)
        if (std::iswcntrl(*p))
            *p = L' ';
}
}

const wchar_t* StatusText(Status status) noexcept
{
    switch (status)
    {
    case Status::Success: return L"성공";
    case Status::Disabled: return L"MCP 꺼짐";
    case Status::Busy: return L"편집 중 — 먼저 완료하거나 취소하세요.";
    case Status::Invalid: return L"잘못된 인수 또는 캔버스 범위를 벗어났습니다.";
    case Status::Expired: return L"명령이 만료되어 실행하지 않았습니다.";
    case Status::Failed: return L"편집을 적용하지 못했습니다.";
    case Status::NoWindow: return L"실행 중인 MyPaint 창이 없습니다.";
    case Status::Unavailable: return L"MyPaint에 연결할 수 없습니다.";
    case Status::ReplyUnknown: return L"응답을 받지 못했습니다. 적용 여부는 MyPaint 로그에서 확인하세요.";
    case Status::Changed: return L"MCP 상태가 바뀌어 이전 명령을 실행하지 않았습니다.";
    }
    return L"알 수 없는 결과";
}

Reply Send(Command command)
{
    const auto sid = LogonSid();
    if (sid.empty())
        return Failure(Status::Unavailable);
    const auto name = PipeName(sid);
    if (!::WaitNamedPipeW(name.c_str(), 1200))
        return Failure(::GetLastError() == ERROR_FILE_NOT_FOUND ? Status::NoWindow : Status::Unavailable);
    const Handle pipe(::CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
        nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr));
    if (!pipe.Good())
        return Failure(::GetLastError() == ERROR_FILE_NOT_FOUND ? Status::NoWindow : Status::Unavailable);
    DWORD mode = PIPE_READMODE_MESSAGE;
    if (!::SetNamedPipeHandleState(pipe.Get(), &mode, nullptr, nullptr))
        return Failure(Status::Unavailable);

    command.deadline = ::GetTickCount64() + CallLimit;
    // Once a write is attempted, a timeout can no longer prove the command was not applied.
    if (!Write(pipe.Get(), nullptr, command.deadline, &command, sizeof(command)))
        return Failure(Status::ReplyUnknown);
    Reply result;
    if (!Read(pipe.Get(), nullptr, command.deadline, &result, sizeof(result)) || result.version != WireVersion)
        return Failure(Status::ReplyUnknown);
    return result;
}

struct PipeHost::State
{
    struct Pending
    {
        Command command{};
        Reply reply{};
        Handle done{::CreateEventW(nullptr, TRUE, FALSE, nullptr)};
        UINT_PTR id = 0;
        std::uint64_t generation = 0;
        std::uint64_t deadline = 0;
        bool dispatched = false;
    };

    State(HWND window, const wchar_t* name, SECURITY_ATTRIBUTES* attributes)
        : target(window), pipe(::CreateNamedPipeW(name,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
            1, sizeof(Reply), sizeof(Command), 0, attributes)) {}

    Reply Receive()
    {
        auto item = std::make_shared<Pending>();
        if (!item->done.Good())
            return Failure(Status::Unavailable);
        if (!Read(pipe.Get(), shutdown.Get(), ::GetTickCount64() + InitialReadLimit,
            &item->command, sizeof(item->command)) || item->command.version != WireVersion)
            return Failure(Status::Invalid);
        CleanLabel(item->command.client);
        CleanLabel(item->command.model);
        item->generation = generation.load();
        item->deadline = (std::min)(item->command.deadline, ::GetTickCount64() + UiLimit);
        item->id = ++nextId;
        if (item->command.deadline == 0 || item->deadline <= ::GetTickCount64())
            return Failure(Status::Expired);
        {
            std::lock_guard<std::mutex> lock(mutex);
            pending = item;
        }
        Reply result = Failure(Status::Unavailable);
        if (::PostMessageW(target, IncomingCommand, item->id, 0))
        {
            const auto wait = Wait(item->done.Get(), shutdown.Get(), item->deadline);
            std::lock_guard<std::mutex> lock(mutex);
            result = wait == WAIT_OBJECT_0 ? item->reply
                : Failure(item->dispatched ? Status::ReplyUnknown : Status::Expired);
            pending.reset();
        }
        else
        {
            std::lock_guard<std::mutex> lock(mutex);
            pending.reset();
        }
        return result;
    }

    void Run() noexcept
    {
        while (::WaitForSingleObject(shutdown.Get(), 0) != WAIT_OBJECT_0)
        {
            DWORD connectError = ERROR_SUCCESS;
            if (!Io(pipe.Get(), shutdown.Get(), 0, nullptr, [&](OVERLAPPED* operation) {
                return ::ConnectNamedPipe(pipe.Get(), operation) != FALSE;
            }, &connectError))
            {
                if (connectError == ERROR_NO_DATA || connectError == ERROR_BROKEN_PIPE
                    || connectError == ERROR_PIPE_NOT_CONNECTED)
                {
                    ::DisconnectNamedPipe(pipe.Get());
                    continue;
                }
                break;
            }

            Reply reply = Failure(Status::Unavailable);
            try { reply = Receive(); }
            catch (...) {}
            if (Write(pipe.Get(), shutdown.Get(), ::GetTickCount64() + 700, &reply, sizeof(reply)))
            {
                // Disconnect discards unread messages; allow the bridge to read and close first.
                char ignored = '\0';
                Read(pipe.Get(), shutdown.Get(), ::GetTickCount64() + 1000, &ignored, 1);
            }
            ::DisconnectNamedPipe(pipe.Get());
        }
    }

    HWND target;
    Handle pipe;
    Handle shutdown{::CreateEventW(nullptr, TRUE, FALSE, nullptr)};
    std::thread worker;
    std::atomic<std::uint64_t> generation{0};
    UINT_PTR nextId = 0;
    std::mutex mutex;
    std::shared_ptr<Pending> pending;
};

PipeHost::PipeHost() = default;
PipeHost::~PipeHost() { Stop(); }

bool PipeHost::Start(HWND target)
{
    Stop();
    try
    {
        const auto sid = LogonSid();
        if (sid.empty())
            return false;
        const auto sddl = L"D:P(A;;GA;;;" + sid + L")";
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        if (!::ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),
            SDDL_REVISION_1, &descriptor, nullptr))
            return false;
        const std::unique_ptr<void, LocalFreeDeleter> guard(descriptor);
        SECURITY_ATTRIBUTES attributes{sizeof(attributes), descriptor, FALSE};
        const auto name = PipeName(sid);
        auto next = std::make_unique<State>(target, name.c_str(), &attributes);
        if (!next->pipe.Good() || !next->shutdown.Good())
            return false;
        next->worker = std::thread([state = next.get()] { state->Run(); });
        m_state = std::move(next);
        return true;
    }
    catch (...) { return false; }
}

void PipeHost::Stop() noexcept
{
    if (!m_state)
        return;
    ::SetEvent(m_state->shutdown.Get());
    if (m_state->worker.joinable())
        m_state->worker.join();
    m_state.reset();
}

void PipeHost::Invalidate() noexcept
{
    if (m_state)
        ++m_state->generation;
}

void PipeHost::Dispatch(UINT_PTR id, const Handler& handler)
{
    if (!m_state)
        return;
    auto& state = *m_state;
    std::shared_ptr<State::Pending> item;
    bool expired = false;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        item = state.pending;
        if (!item || item->id != id || item->dispatched)
            return;
        expired = item->deadline <= ::GetTickCount64();
        item->dispatched = true;
    }

    Reply reply = Failure(Status::Failed);
    try { reply = handler(item->command, item->generation == state.generation.load(), expired); }
    catch (...) {}
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        item->reply = reply;
        ::SetEvent(item->done.Get());
    }
}
}
}
