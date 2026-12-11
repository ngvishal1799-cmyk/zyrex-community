#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <cstdint>

// Protocol Definitions (Shared with Android Backend & Direct Lib)
#define KCTP_MAGIC          0x4B435450 // "KCTP" in ASCII
#define KCTP_DEFAULT_PORT   13337
#define KCTP_MAX_MSG_LEN    64

enum KctpCommand : uint16_t {
    KCTP_CMD_NONE            = 0,
    KCTP_CMD_PING            = 1,
    KCTP_CMD_PONG            = 2,
    KCTP_CMD_SET_FEATURE     = 3,
    KCTP_CMD_GET_STATUS      = 4,
    KCTP_CMD_STATUS_REPORT   = 5,
    KCTP_CMD_RESET_ALL       = 6,
    KCTP_CMD_HEARTBEAT       = 7,
    KCTP_CMD_HEARTBEAT_ACK   = 8,
    KCTP_CMD_RESPONSE        = 9
};

enum KctpStatus : int32_t {
    KCTP_STATUS_OK           = 0,
    KCTP_STATUS_ERR          = 1,
    KCTP_STATUS_UNKNOWN_CMD  = 2,
    KCTP_STATUS_DAEMON_WAIT  = 3,
    KCTP_STATUS_DUPLICATE    = 4
};

#pragma pack(push, 1)

struct KctpHeader {
    uint32_t magic;         // KCTP_MAGIC
    uint32_t seq;           // Sequence number
    uint16_t cmd;           // KctpCommand
    uint16_t payload_size;  // Size of following payload
};

struct KctpCmdPayload {
    int32_t  feature_id;    // Backend ID (e.g. 102, 1063, 5658)
    int32_t  value;         // Integer value / boolean (0 or 1)
    float    float_val;     // Float value for sliders
};

struct KctpRespPayload {
    uint32_t ack_seq;       // Acknowledged command seq
    int32_t  status;        // KctpStatus
    int32_t  feature_id;    // Echoed ID
    int32_t  value;         // Echoed value
    char     message[KCTP_MAX_MSG_LEN]; // Description
};

// Direct \0FHKFKLFLF Lib Protocol (libamithcore.so in-game server)
struct DirectLibRequest {
    int32_t  Mode;
    bool     boolean;
    int32_t  value;
    int32_t  ScreenWidth;
    int32_t  ScreenHeight;
    uint64_t playerPtr;
};

struct DirectVector3 {
    float x, y, z;
};

struct DirectPlayerData {
    DirectVector3 headPosition;
    DirectVector3 bottomPlayerPosition;
    float         health;
    char          name[128];
    bool          isDieing;
    bool          isBot;
    bool          isInVehicle;
    float         distance;
    uint64_t      playerPtr;
};

#define DIRECT_MAX_PLAYERS 60
struct DirectLibResponse {
    bool             Success;
    int32_t          PlayerCount;
    DirectPlayerData Players[DIRECT_MAX_PLAYERS];
    int32_t          matchAlive;
    int32_t          remainingTimeSeconds;
    DirectVector3    localHeadPosition;
};

#pragma pack(pop)

namespace ControllerTcp {

    enum class State {
        Disconnected,
        Connecting,
        Connected,
        Error
    };

    enum class BackendProtocol {
        Unknown,
        DirectLib,  // Connected directly to libamithcore.so (\0FHKFKLFLF) via ADB
        KctpBridge  // Legacy bridge connection
    };

    struct StatusLog {
        uint32_t seq;
        int feature_id;
        int value;
        int status;
        std::string message;
        float timestamp;
    };

    void Initialize();
    void Shutdown();

    // Connection Control
    // allow_inject: ADB staging is only attempted for an explicit user connect.
    void Connect(const std::string& host, int port, bool allow_inject = true);
    void Disconnect();
    void SetAutoReconnect(bool enable);
    void SetTargetPort(int port);
    void SetTargetHost(const std::string& host);

    // State Queries
    State GetState();
    const char* GetStateLabel();
    bool IsConnected();
    bool IsDirectLibMode();
    BackendProtocol GetProtocol();
    int GetPingMs();
    int GetActivePort();
    int GetTargetPort();
    std::string GetLastMessage();
    std::vector<StatusLog> GetRecentLogs(int max_count = 6);

    // Command Dispatch
    bool SendFeature(int feature_id, int value, float float_val = 0.0f);
    bool SendResetAll();
    bool SendPing();

    // ADB Direct Injection & Forwarding (No APK needed)
    bool RunAdbDirectInject(int port = KCTP_DEFAULT_PORT);
    bool RunAdbForward(int port = KCTP_DEFAULT_PORT);
}
