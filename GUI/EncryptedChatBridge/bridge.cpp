#include "pch.h"
#include "../../POC/connection.hpp"

#include <string>
#include <vector>
#include <windows.h>

Connection& GetConnection()
{
    static Connection connection;
    return connection;
}

std::string ConvertToUtf8(const wchar_t* text)
{
    if (text == nullptr)
    {
        return "";
    }

    int size = WideCharToMultiByte(
        CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);

    if (size <= 1)
    {
        return "";
    }

    std::vector<char> buffer(size);

    WideCharToMultiByte(
        CP_UTF8, 0, text, -1, buffer.data(), size, nullptr, nullptr);

    return std::string(buffer.data());
}

bool ConvertFromUtf8(
    const std::string& text,
    wchar_t* output,
    int outputSize)
{
    if (output == nullptr || outputSize <= 0)
    {
        return false;
    }

    int needed = MultiByteToWideChar(
        CP_UTF8, 0, text.c_str(), -1, nullptr, 0);

    if (needed <= 0 || needed > outputSize)
    {
        output[0] = L'\0';
        return false;
    }

    return MultiByteToWideChar(
        CP_UTF8, 0, text.c_str(), -1, output, outputSize) > 0;
}

extern "C" __declspec(dllexport) int __cdecl Chat_Host(int port)
{
    return GetConnection().establish_as_host(port) ? 1 : 0;
}

extern "C" __declspec(dllexport) int __cdecl Chat_Connect(
    const wchar_t* ip,
    int port)
{
    std::string address = ConvertToUtf8(ip);

    return GetConnection().establish_as_client(address, port) ? 1 : 0;
}

extern "C" __declspec(dllexport) int __cdecl Chat_SendMessage(
    const wchar_t* message)
{
    std::string text = ConvertToUtf8(message);

    return GetConnection().send_secure_msg(text) ? 1 : 0;
}

extern "C" __declspec(dllexport) int __cdecl Chat_ReceiveMessage(
    wchar_t* output,
    int outputSize)
{
    std::string message = GetConnection().receive_secure_msg();

    if (message.empty())
    {
        return 0;
    }

    if (!ConvertFromUtf8(message, output, outputSize))
    {
        return -1;
    }

    return 1;
}

extern "C" __declspec(dllexport) int __cdecl Chat_IsConnected()
{
    return GetConnection().is_alive() ? 1 : 0;
}

extern "C" __declspec(dllexport) void __cdecl Chat_Disconnect()
{
    GetConnection().stop();
}