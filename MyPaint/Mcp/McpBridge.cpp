#include "pch.h"
#include "McpPipe.h"

#include <roapi.h>
#include <windows.data.json.h>
#include <wrl.h>
#include <wrl/wrappers/corewrappers.h>
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <string>

#pragma comment(lib, "runtimeobject.lib")

namespace paint
{
namespace mcp
{
namespace
{
using namespace ABI::Windows::Data::Json;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HString;
using Microsoft::WRL::Wrappers::HStringReference;

constexpr char Tools[] = R"json({
  "tools": [
    {
      "name": "get_canvas_state",
      "description": "Read the size (image pixels), view zoom, and unsaved state of the open MyPaint canvas.",
      "inputSchema": {"type":"object","properties":{},"additionalProperties":false}
    },
    {
      "name": "set_zoom",
      "description": "Set the open MyPaint view zoom without changing the image pixels.",
      "inputSchema": {"type":"object","properties":{"percent":{"type":"integer","minimum":25,"maximum":800}},"required":["percent"],"additionalProperties":false}
    },
    {
      "name": "draw_line",
      "description": "Draw one undoable straight line between two zero-based image pixel coordinates in MyPaint. Both points must be inside the image.",
      "inputSchema": {
        "type":"object",
        "properties":{
          "x1":{"type":"integer","minimum":0,"maximum":4095},
          "y1":{"type":"integer","minimum":0,"maximum":4095},
          "x2":{"type":"integer","minimum":0,"maximum":4095},
          "y2":{"type":"integer","minimum":0,"maximum":4095},
          "color":{"type":"string","pattern":"^#[0-9A-Fa-f]{6}$"},
          "width":{"type":"integer","minimum":1,"maximum":64}
        },
        "required":["x1","y1","x2","y2","color","width"],
        "additionalProperties":false
      }
    }
  ]
})json";

class Apartment
{
public:
    Apartment() noexcept : m_status(::RoInitialize(RO_INIT_MULTITHREADED)) {}
    ~Apartment() { if (SUCCEEDED(m_status)) ::RoUninitialize(); }
    bool Ready() const noexcept { return SUCCEEDED(m_status) || m_status == RPC_E_CHANGED_MODE; }

private:
    HRESULT m_status;
};

bool ValidHandle(HANDLE handle) noexcept
{
    return handle != nullptr && handle != INVALID_HANDLE_VALUE;
}

bool WriteAll(HANDLE handle, const std::string& bytes) noexcept
{
    if (!ValidHandle(handle))
        return false;
    std::size_t cursor = 0;
    while (cursor < bytes.size())
    {
        const DWORD count = static_cast<DWORD>((std::min)(bytes.size() - cursor, std::size_t(8192)));
        DWORD written = 0;
        if (!::WriteFile(handle, bytes.data() + cursor, count, &written, nullptr) || written == 0)
            return false;
        cursor += written;
    }
    return true;
}

class Lines
{
public:
    explicit Lines(HANDLE input) noexcept : m_input(input) {}
    bool Read(std::string& line, bool& oversized)
    {
        constexpr std::size_t Limit = 64 * 1024;
        line.clear();
        oversized = false;
        for (;;)
        {
            if (m_cursor == m_count)
            {
                m_cursor = m_count = 0;
                if (!::ReadFile(m_input, m_buffer, sizeof(m_buffer), &m_count, nullptr) || m_count == 0)
                    return !line.empty() || oversized;
            }
            const char next = m_buffer[m_cursor++];
            if (next == '\n')
                return true;
            if (line.size() == Limit)
                oversized = true;
            if (!oversized)
                line.push_back(next);
        }
    }

private:
    HANDLE m_input;
    char m_buffer[4096]{};
    DWORD m_cursor = 0;
    DWORD m_count = 0;
};

std::wstring ToWide(const std::string& text)
{
    if (text.empty())
        return {};
    const int length = static_cast<int>(text.size());
    const int count = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, nullptr, 0);
    if (count <= 0)
        return {};
    std::wstring result(static_cast<std::size_t>(count), L'\0');
    if (::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, &result[0], count) != count)
        return {};
    return result;
}

std::string ToUtf8(const wchar_t* text, unsigned length)
{
    if (length == 0)
        return {};
    const int count = ::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text,
        static_cast<int>(length), nullptr, 0, nullptr, nullptr);
    if (count <= 0)
        return {};
    std::string result(static_cast<std::size_t>(count), '\0');
    if (::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, static_cast<int>(length),
        &result[0], count, nullptr, nullptr) != count)
        return {};
    return result;
}

std::wstring WideValue(const HString& value)
{
    unsigned length = 0;
    const auto text = value.GetRawBuffer(&length);
    return length == 0 ? std::wstring{} : std::wstring(text, length);
}

bool String(IJsonObject* object, const wchar_t* key, std::wstring& value)
{
    HString text;
    if (object == nullptr || FAILED(object->GetNamedString(HStringReference(key).Get(), text.GetAddressOf())))
        return false;
    value = WideValue(text);
    return true;
}

ComPtr<IJsonObject> Object(IJsonObject* parent, const wchar_t* key)
{
    ComPtr<IJsonObject> object;
    if (parent != nullptr)
        parent->GetNamedObject(HStringReference(key).Get(), object.GetAddressOf());
    return object;
}

bool Integer(IJsonObject* object, const wchar_t* key, int minimum, int maximum, std::int32_t& value)
{
    double number = 0;
    if (object == nullptr || FAILED(object->GetNamedNumber(HStringReference(key).Get(), &number))
        || !std::isfinite(number) || number < minimum || number > maximum || std::floor(number) != number)
        return false;
    value = static_cast<std::int32_t>(number);
    return true;
}

int Nibble(wchar_t ch) noexcept
{
    if (ch >= L'0' && ch <= L'9') return ch - L'0';
    if (ch >= L'A' && ch <= L'F') return ch - L'A' + 10;
    if (ch >= L'a' && ch <= L'f') return ch - L'a' + 10;
    return -1;
}

bool Color(IJsonObject* object, std::uint32_t& output)
{
    std::wstring color;
    if (!String(object, L"color", color) || color.size() != 7 || color[0] != L'#')
        return false;
    std::uint32_t value = 0;
    for (std::size_t i = 1; i < color.size(); ++i)
    {
        const int nibble = Nibble(color[i]);
        if (nibble < 0)
            return false;
        value = (value << 4) + static_cast<std::uint32_t>(nibble);
    }
    output = value;
    return true;
}

void CopyLabel(wchar_t (&out)[MaxLabel], const std::wstring& name) noexcept
{
    const auto count = (std::min)(name.size(), static_cast<std::size_t>(MaxLabel - 1));
    for (std::size_t i = 0; i < count; ++i)
        out[i] = std::iswcntrl(name[i]) ? L' ' : name[i];
}

class Protocol
{
public:
    explicit Protocol(const std::wstring& label) : m_configuredModel(label) {}

    bool Prepare()
    {
        return SUCCEEDED(::RoGetActivationFactory(
            HStringReference(RuntimeClass_Windows_Data_Json_JsonValue).Get(),
            IID_PPV_ARGS(m_json.GetAddressOf())));
    }

    std::string Handle(const std::string& message, bool oversized)
    {
        const auto wide = oversized ? std::wstring{} : ToWide(message);
        if (wide.empty())
            return Error("null", -32700, L"Parse error");
        HString source;
        ComPtr<IJsonValue> value;
        boolean parsed = false;
        if (FAILED(source.Set(wide.data(), static_cast<unsigned>(wide.size())))
            || FAILED(m_json->TryParse(source.Get(), value.GetAddressOf(), &parsed)) || !parsed || !value)
            return Error("null", -32700, L"Parse error");

        ComPtr<IJsonObject> request;
        std::wstring jsonrpc, method;
        if (FAILED(value->GetObject(request.GetAddressOf()))
            || !String(request.Get(), L"jsonrpc", jsonrpc) || jsonrpc != L"2.0"
            || !String(request.Get(), L"method", method))
            return Error("null", -32600, L"Invalid Request");

        ComPtr<IJsonValue> idValue;
        if (FAILED(request->GetNamedValue(HStringReference(L"id").Get(), idValue.GetAddressOf())))
        {
            if (method == L"notifications/initialized" && m_initializing)
                m_ready = true;
            return {};
        }
        JsonValueType idType{};
        HString idText;
        if (!idValue || FAILED(idValue->get_ValueType(&idType))
            || (idType != JsonValueType_Number && idType != JsonValueType_String)
            || FAILED(idValue->Stringify(idText.GetAddressOf())))
            return Error("null", -32600, L"Invalid Request ID");
        const auto id = Utf8(idText);
        if (id.empty())
            return Error("null", -32600, L"Invalid Request ID");

        auto params = Object(request.Get(), L"params");
        if (method == L"ping")
            return Result(id, "{}");
        if (method == L"initialize")
            return Initialize(id, params.Get());
        if (!m_ready)
            return Error(id, -32600, L"MCP session is not initialized");
        if (method == L"tools/list")
        {
            // Keep one JSON-RPC message on one line, including static schemas.
            auto result = std::string(Tools);
            result.erase(std::remove(result.begin(), result.end(), '\n'), result.end());
            return Result(id, result);
        }
        if (method == L"tools/call")
            return Invoke(id, params.Get());
        return Error(id, -32601, L"Method not found");
    }

private:
    std::string Initialize(const std::string& id, IJsonObject* params)
    {
        std::wstring version;
        const auto info = Object(params, L"clientInfo");
        if (m_initializing || !String(params, L"protocolVersion", version) || !info
            || !String(info.Get(), L"name", m_client))
            return Error(id, -32602, L"Invalid initialize parameters");

        m_initializing = true;
        if (version != L"2024-11-05" && version != L"2025-03-26" && version != L"2025-06-18"
            && version != L"2025-11-25")
            version = L"2025-11-25";
        String(info.Get(), L"model", m_reportedModel);
        return Result(id, "{\"protocolVersion\":" + Quote(version)
            + ",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":\"MyPaint\",\"version\":\"1.0.0\"}}");
    }

    std::string Invoke(const std::string& id, IJsonObject* params)
    {
        std::wstring name;
        if (!String(params, L"name", name))
            return Error(id, -32602, L"Missing tool name");
        auto args = Object(params, L"arguments");
        Command command{};
        CopyLabel(command.client, m_client);
        if (!m_reportedModel.empty())
        {
            command.modelSource = ModelSource::Client;
            CopyLabel(command.model, m_reportedModel);
        }
        else if (!m_configuredModel.empty())
        {
            command.modelSource = ModelSource::Configured;
            CopyLabel(command.model, m_configuredModel);
        }

        if (name == L"get_canvas_state")
            command.tool = Tool::State;
        else if (name == L"set_zoom")
        {
            command.tool = Tool::Zoom;
            if (!Integer(args.Get(), L"percent", 25, 800, command.percent))
                return ToolError(id, StatusText(Status::Invalid));
        }
        else if (name == L"draw_line")
        {
            command.tool = Tool::Line;
            if (!Integer(args.Get(), L"x1", 0, 4095, command.x1)
                || !Integer(args.Get(), L"y1", 0, 4095, command.y1)
                || !Integer(args.Get(), L"x2", 0, 4095, command.x2)
                || !Integer(args.Get(), L"y2", 0, 4095, command.y2)
                || !Integer(args.Get(), L"width", 1, 64, command.width) || !Color(args.Get(), command.color))
                return ToolError(id, StatusText(Status::Invalid));
        }
        else
            return Error(id, -32602, L"Unknown MyPaint tool");

        const auto reply = Send(command);
        if (reply.status != Status::Success)
            return ToolError(id, StatusText(reply.status));
        const auto data = "{\"width\":" + std::to_string(reply.width)
            + ",\"height\":" + std::to_string(reply.height)
            + ",\"zoom\":" + std::to_string(reply.zoom)
            + ",\"dirty\":" + (reply.dirty != 0 ? "true" : "false") + "}";
        const std::wstring text(data.begin(), data.end());
        return Result(id, "{\"content\":[{\"type\":\"text\",\"text\":" + Quote(text)
            + "}],\"structuredContent\":" + data + ",\"isError\":false}");
    }

    static std::string Utf8(const HString& value)
    {
        unsigned length = 0;
        const auto text = value.GetRawBuffer(&length);
        return ToUtf8(text, length);
    }

    std::string Quote(const std::wstring& value) const
    {
        ComPtr<IJsonValue> result;
        HString input, serialized;
        if (FAILED(input.Set(value.data(), static_cast<unsigned>(value.size())))
            || FAILED(m_json->CreateStringValue(input.Get(), result.GetAddressOf()))
            || FAILED(result->Stringify(serialized.GetAddressOf())))
            return "\"\"";
        const auto text = Utf8(serialized);
        return text.empty() ? "\"\"" : text;
    }

    static std::string Result(const std::string& id, const std::string& payload)
    {
        return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"result\":" + payload + "}";
    }

    std::string Error(const std::string& id, int code, const wchar_t* message) const
    {
        return "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"error\":{\"code\":"
            + std::to_string(code) + ",\"message\":" + Quote(message) + "}}";
    }

    std::string ToolError(const std::string& id, const wchar_t* message) const
    {
        return Result(id, "{\"content\":[{\"type\":\"text\",\"text\":" + Quote(message)
            + "}],\"isError\":true}");
    }

    ComPtr<IJsonValueStatics> m_json;
    std::wstring m_configuredModel;
    std::wstring m_reportedModel;
    std::wstring m_client;
    bool m_initializing = false;
    bool m_ready = false;
};
}

int RunBridge(const std::wstring& configuredModel)
{
    const HANDLE input = ::GetStdHandle(STD_INPUT_HANDLE);
    const HANDLE output = ::GetStdHandle(STD_OUTPUT_HANDLE);
    const HANDLE errors = ::GetStdHandle(STD_ERROR_HANDLE);
    if (!ValidHandle(input) || !ValidHandle(output))
        return 2;
    try
    {
        Apartment apartment;
        Protocol protocol(configuredModel);
        if (!apartment.Ready() || !protocol.Prepare())
        {
            WriteAll(errors, "MyPaint MCP: Windows JSON initialization failed.\n");
            return 3;
        }
        Lines lines(input);
        std::string line;
        bool oversized = false;
        while (lines.Read(line, oversized))
        {
            const auto reply = protocol.Handle(line, oversized);
            if (!reply.empty() && !WriteAll(output, reply + "\n"))
                return 0;
        }
        return 0;
    }
    catch (...)
    {
        WriteAll(errors, "MyPaint MCP: stdio server stopped.\n");
        return 3;
    }
}
}
}
