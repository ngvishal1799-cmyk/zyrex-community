#pragma once

#include <string>
#include <vector>
#include <windows.h>

namespace KeyAuth
{
    class api
    {
    public:
        std::string name;
        std::string ownerid;
        std::string version;
        std::string url;
        std::string path;

        struct response_data
        {
            bool success = false;
            std::string message;
        } response;

        struct app_data_structure
        {
            std::string numUsers;
            std::string numOnlineUsers;
            std::string numKeys;
            std::string version;
            std::string customerPanelLink;
        } app_data;

        struct user_data_structure
        {
            std::string username;
            std::string ip;
            std::string hwid;
            std::string createdate;
            std::string lastlogin;
            std::string expires;
        } user_data;

        api(std::string name, std::string ownerid, std::string version, std::string url, std::string path = "");

        void init();
        void license(std::string key);
        void login(std::string username, std::string pass);

        bool is_initialized() const { return initialized_; }
        const std::string& get_sessionid() const { return sessionid_; }

    private:
        std::string sessionid_;
        bool initialized_ = false;

        std::string req(const std::string& post_data);
    };
}
