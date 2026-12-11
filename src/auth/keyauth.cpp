#include "keyauth.hpp"

#include <windows.h>
#include <wininet.h>
#include <sstream>
#include <iomanip>
#include <algorithm>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "advapi32.lib")

namespace KeyAuth
{
    namespace
    {
        std::string url_encode(const std::string& value)
        {
            std::ostringstream escaped;
            escaped.fill('0');
            escaped << std::hex;

            for (unsigned char c : value)
            {
                if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
                {
                    escaped << c;
                }
                else
                {
                    escaped << std::uppercase;
                    escaped << '%' << std::setw(2) << int(c);
                    escaped << std::nouppercase;
                }
            }

            return escaped.str();
        }

        std::string get_hwid()
        {
            HKEY hKey;
            char buffer[256] = { 0 };
            DWORD size = sizeof(buffer);
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS)
            {
                RegQueryValueExA(hKey, "MachineGuid", NULL, NULL, (LPBYTE)buffer, &size);
                RegCloseKey(hKey);
            }
            if (buffer[0] == '\0')
            {
                strcpy_s(buffer, "12345678901234567890123456789012");
            }
            return std::string(buffer);
        }

        std::string json_extract_string(const std::string& json, const std::string& key)
        {
            const std::string pattern = "\"" + key + "\":\"";
            const size_t pos = json.find(pattern);
            if (pos == std::string::npos)
                return "";

            const size_t start = pos + pattern.length();
            std::string result;
            bool escaped = false;
            for (size_t i = start; i < json.length(); ++i)
            {
                char c = json[i];
                if (escaped)
                {
                    result += c;
                    escaped = false;
                }
                else if (c == '\\')
                {
                    escaped = true;
                }
                else if (c == '"')
                {
                    break;
                }
                else
                {
                    result += c;
                }
            }
            return result;
        }

        bool json_extract_bool(const std::string& json, const std::string& key, bool default_val = false)
        {
            // Look for "key":true or "key": true
            const std::string pattern = "\"" + key + "\"";
            const size_t pos = json.find(pattern);
            if (pos == std::string::npos)
                return default_val;

            const size_t colon = json.find(':', pos + pattern.length());
            if (colon == std::string::npos)
                return default_val;

            size_t val_pos = colon + 1;
            while (val_pos < json.length() && (json[val_pos] == ' ' || json[val_pos] == '\t' || json[val_pos] == '\r' || json[val_pos] == '\n'))
                val_pos++;

            if (json.compare(val_pos, 4, "true") == 0)
                return true;
            if (json.compare(val_pos, 5, "false") == 0)
                return false;

            return default_val;
        }
    }

    api::api(std::string name, std::string ownerid, std::string version, std::string url, std::string path)
        : name(std::move(name)), ownerid(std::move(ownerid)), version(std::move(version)), url(std::move(url)), path(std::move(path))
    {
    }

    std::string api::req(const std::string& post_data)
    {
        std::string response;

        HINTERNET hInternet = InternetOpenA("KeyAuthApp", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
        if (!hInternet)
            return "";

        // 8 second timeout
        DWORD timeout_ms = 8000;
        InternetSetOptionA(hInternet, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout_ms, sizeof(timeout_ms));
        InternetSetOptionA(hInternet, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout_ms, sizeof(timeout_ms));
        InternetSetOptionA(hInternet, INTERNET_OPTION_SEND_TIMEOUT, &timeout_ms, sizeof(timeout_ms));

        // Connect to keyauth.win
        HINTERNET hConnect = InternetConnectA(hInternet, "keyauth.win", INTERNET_DEFAULT_HTTPS_PORT, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0);
        if (!hConnect)
        {
            InternetCloseHandle(hInternet);
            return "";
        }

        const char* acceptTypes[] = { "application/json", "*/*", NULL };
        DWORD flags = INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_DONT_CACHE | INTERNET_FLAG_NO_AUTO_REDIRECT;
        HINTERNET hRequest = HttpOpenRequestA(hConnect, "POST", "/api/1.3/", NULL, NULL, acceptTypes, flags, 0);
        if (!hRequest)
        {
            InternetCloseHandle(hConnect);
            InternetCloseHandle(hInternet);
            return "";
        }

        std::string headers = "Content-Type: application/x-www-form-urlencoded\r\n";
        BOOL sent = HttpSendRequestA(hRequest, headers.c_str(), static_cast<DWORD>(headers.length()),
            (LPVOID)post_data.c_str(), static_cast<DWORD>(post_data.length()));

        if (sent)
        {
            char buffer[4096];
            DWORD bytesRead = 0;
            while (InternetReadFile(hRequest, buffer, sizeof(buffer) - 1, &bytesRead) && bytesRead > 0)
            {
                buffer[bytesRead] = '\0';
                response.append(buffer, bytesRead);
            }
        }

        InternetCloseHandle(hRequest);
        InternetCloseHandle(hConnect);
        InternetCloseHandle(hInternet);
        return response;
    }

    void api::init()
    {
        std::string post_data = "type=init"
            "&ver=" + url_encode(version) +
            "&name=" + url_encode(name) +
            "&ownerid=" + url_encode(ownerid);

        std::string raw_resp = req(post_data);
        if (raw_resp.empty())
        {
            response.success = false;
            response.message = "Failed to connect to authentication server. Check your connection.";
            initialized_ = false;
            return;
        }

        response.success = json_extract_bool(raw_resp, "success", false);
        response.message = json_extract_string(raw_resp, "message");

        if (response.success)
        {
            sessionid_ = json_extract_string(raw_resp, "sessionid");
            app_data.version = json_extract_string(raw_resp, "version");
            app_data.customerPanelLink = json_extract_string(raw_resp, "customerPanelLink");
            initialized_ = true;
        }
        else
        {
            initialized_ = false;
        }
    }

    void api::license(std::string key)
    {
        if (!initialized_)
        {
            init();
            if (!initialized_)
            {
                response.success = false;
                if (response.message.empty())
                    response.message = "Failed to initialize server connection. Check connection.";
                return;
            }
        }

        const std::string hwid = get_hwid();
        std::string post_data = "type=license"
            "&key=" + url_encode(key) +
            "&hwid=" + url_encode(hwid) +
            "&sessionid=" + url_encode(sessionid_) +
            "&name=" + url_encode(name) +
            "&ownerid=" + url_encode(ownerid);

        std::string raw_resp = req(post_data);
        if (raw_resp.empty())
        {
            response.success = false;
            response.message = "Failed to connect to authentication server. Request timed out.";
            return;
        }

        response.success = json_extract_bool(raw_resp, "success", false);
        response.message = json_extract_string(raw_resp, "message");

        if (response.message.empty())
        {
            response.message = response.success ? "Successfully authenticated!" : "Authentication rejected.";
        }
    }

    void api::login(std::string username, std::string pass)
    {
        if (!initialized_)
        {
            init();
            if (!initialized_)
            {
                response.success = false;
                if (response.message.empty())
                    response.message = "Failed to initialize server connection. Check connection.";
                return;
            }
        }

        const std::string hwid = get_hwid();
        std::string post_data = "type=login"
            "&username=" + url_encode(username) +
            "&pass=" + url_encode(pass) +
            "&hwid=" + url_encode(hwid) +
            "&sessionid=" + url_encode(sessionid_) +
            "&name=" + url_encode(name) +
            "&ownerid=" + url_encode(ownerid);

        std::string raw_resp = req(post_data);
        if (raw_resp.empty())
        {
            response.success = false;
            response.message = "Failed to connect to authentication server. Request timed out.";
            return;
        }

        response.success = json_extract_bool(raw_resp, "success", false);
        response.message = json_extract_string(raw_resp, "message");
        if (response.message.empty())
            response.message = response.success ? "Successfully authenticated!" : "Authentication rejected.";
    }
}
