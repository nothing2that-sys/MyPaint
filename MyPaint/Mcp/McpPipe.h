#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace paint
{
namespace mcp
{
constexpr UINT IncomingCommand = WM_APP + 24;
constexpr std::uint32_t WireVersion = 1;
constexpr unsigned MaxLabel = 80;

enum class Tool : std::uint32_t { State = 1, Zoom, Line };
enum class Status : std::uint32_t
{
    Success = 1, Disabled, Busy, Invalid, Expired, Failed,
    NoWindow, Unavailable, ReplyUnknown, Changed
};
enum class ModelSource : std::uint32_t { Missing, Configured, Client };

struct Command
{
    std::uint64_t deadline = 0;
    std::uint32_t version = WireVersion;
    Tool tool = Tool::State;
    ModelSource modelSource = ModelSource::Missing;
    std::int32_t percent = 0;
    std::int32_t x1 = 0;
    std::int32_t y1 = 0;
    std::int32_t x2 = 0;
    std::int32_t y2 = 0;
    std::int32_t width = 0;
    std::uint32_t color = 0;
    wchar_t client[MaxLabel]{};
    wchar_t model[MaxLabel]{};
};

struct Reply
{
    std::uint32_t version = WireVersion;
    Status status = Status::Failed;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t zoom = 0;
    std::uint32_t dirty = 0;
};

const wchar_t* StatusText(Status status) noexcept;
Reply Send(Command command);
int RunBridge(const std::wstring& configuredModel);

class PipeHost
{
public:
    using Handler = std::function<Reply(const Command&, bool current, bool expired)>;
    PipeHost();
    ~PipeHost();
    PipeHost(const PipeHost&) = delete;
    PipeHost& operator=(const PipeHost&) = delete;
    bool Start(HWND target);
    void Stop() noexcept;
    void Invalidate() noexcept;
    void Dispatch(UINT_PTR id, const Handler& handler);

private:
    struct State;
    std::unique_ptr<State> m_state;
};
}
}
