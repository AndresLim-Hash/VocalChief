#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <winsock2.h>
 #include <ws2tcpip.h>
 #pragma comment (lib, "ws2_32.lib")
#else
 #include <arpa/inet.h>
 #include <netinet/in.h>
 #include <sys/socket.h>
 #include <sys/time.h>
 #include <unistd.h>
#endif

#include "MasterLink.h"

#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstring>

namespace masterlink
{
namespace
{
constexpr int maxSections = 1024;

long long nowMs() noexcept
{
    return std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
}

struct Arg { char type = 0; double number = 0.0; std::string text; };

/** Lector de un mensaje OSC. Todo lo que no cuadre con el tamaño recibido se rechaza. */
struct Reader
{
    const char* p;
    size_t left;

    bool string (std::string& out)
    {
        const void* end = std::memchr (p, 0, left);
        if (end == nullptr)
            return false;
        const size_t length = (size_t) (static_cast<const char*> (end) - p), padded = (length + 4) & ~(size_t) 3;
        if (padded > left)
            return false;
        out.assign (p, length);
        p += padded;
        left -= padded;
        return true;
    }
    template <typename Bits, typename Value>
    bool number (double& out)
    {
        if (left < sizeof (Bits))
            return false;
        Bits bits = 0;
        for (size_t i = 0; i < sizeof (Bits); ++i)
            bits = (Bits) ((bits << 8) | (unsigned char) p[i]);
        Value value;
        std::memcpy (&value, &bits, sizeof value);
        out = (double) value;
        p += sizeof (Bits);
        left -= sizeof (Bits);
        return std::isfinite (out);
    }
};

bool parse (const char* data, size_t size, std::string& address, std::vector<Arg>& args)
{
    Reader r { data, size };
    std::string types;
    if (! r.string (address) || ! r.string (types) || types.empty() || types[0] != ',')
        return false;
    for (size_t i = 1; i < types.size(); ++i)
    {
        Arg a;
        a.type = types[i];
        bool ok = false;
        switch (a.type)
        {
            case 'i': ok = r.number<uint32_t, int32_t> (a.number); break;
            case 'f': ok = r.number<uint32_t, float> (a.number); break;
            case 'h': ok = r.number<uint64_t, int64_t> (a.number); break;
            case 'd': ok = r.number<uint64_t, double> (a.number); break;
            case 's':
            case 'S': ok = r.string (a.text); break;
            default: break;
        }
        if (! ok)
            return false;
        args.push_back (std::move (a));
    }
    return true;
}

/** Entero dentro de [lo, hi]. */
bool integer (const std::vector<Arg>& a, size_t i, int lo, int hi, int& out)
{
    if (i >= a.size() || a[i].type == 's' || a[i].type == 'S' || a[i].number < lo || a[i].number > hi)
        return false;
    out = (int) a[i].number;
    return true;
}

/** Un nombre: Max manda como número el que solo tiene cifras (una escena llamada «2»). */
std::string textOf (const Arg& a)
{
    if (a.type == 's' || a.type == 'S')
        return a.text;
    if (a.number == std::floor (a.number) && std::abs (a.number) < 1.0e15)
        return std::to_string ((long long) a.number);
    auto s = std::to_string (a.number);
    s.erase (s.find_last_not_of ('0') + 1);
    return s;
}

#ifdef _WIN32
using Socket = SOCKET;
void close (Socket s) { ::closesocket (s); }
#else
using Socket = int;
void close (Socket s) { ::close (s); }
#endif
bool valid (Socket s)
{
   #ifdef _WIN32
    return s != INVALID_SOCKET;
   #else
    return s >= 0;
   #endif
}
}

std::shared_ptr<Receiver> Receiver::shared()
{
    static std::mutex m;
    static std::weak_ptr<Receiver> existing;
    const std::lock_guard<std::mutex> guard (m);
    auto r = existing.lock();
    if (r == nullptr)
    {
        r = std::make_shared<Receiver>();
        existing = r;
    }
    return r;
}

Receiver::Receiver()
{
   #ifdef _WIN32
    WSADATA data;
    started = WSAStartup (MAKEWORD (2, 2), &data) == 0;
    if (! started)
        return;
   #endif
    for (int port = firstPort; port < firstPort + numPorts && boundPort == 0; ++port)
    {
        const Socket s = ::socket (AF_INET, SOCK_DGRAM, 0);
        if (! valid (s))
            break;
       #ifdef _WIN32
        // Sin esto, otro programa con SO_REUSEADDR podría quedarse con los paquetes.
        BOOL exclusive = TRUE;
        ::setsockopt (s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*> (&exclusive), sizeof exclusive);
        DWORD wait = 100;
       #else
        timeval wait { 0, 100000 };
       #endif
        ::setsockopt (s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*> (&wait), sizeof wait);
        sockaddr_in a {};
        a.sin_family = AF_INET;
        a.sin_port = htons ((unsigned short) port);
        a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
        if (::bind (s, reinterpret_cast<const sockaddr*> (&a), sizeof a) == 0)
        {
            socketHandle = (std::intptr_t) s;
            boundPort = port;
        }
        else
            close (s);
    }
    if (boundPort != 0)
        thread = std::thread ([this] { run(); });
}

Receiver::~Receiver()
{
    stopping = true;
    if (thread.joinable())
        thread.join();
    if (boundPort != 0)
        close ((Socket) socketHandle);
   #ifdef _WIN32
    if (started)
        WSACleanup();
   #endif
}

void Receiver::run()
{
    std::vector<char> buffer (65536);
    while (! stopping.load())
    {
        const auto n = ::recv ((Socket) socketHandle, buffer.data(), (int) buffer.size(), 0);
        if (n > 0)
            handle (buffer.data(), (size_t) n);
        else if (n < 0)
        {
           #ifdef _WIN32
            const bool waiting = WSAGetLastError() == WSAETIMEDOUT;
           #else
            const bool waiting = errno == EAGAIN || errno == EWOULDBLOCK;
           #endif
            if (! waiting) // un error que se repite no debe ocupar un núcleo
                std::this_thread::sleep_for (std::chrono::milliseconds (50));
        }
    }
}

Key Receiver::key() const noexcept
{
    const auto k = packedKey.load (std::memory_order_relaxed);
    return { (k & 1u) != 0, (k & 2u) != 0, (int) ((k >> 4) & 15u), (int) ((k >> 8) & 0xfffu) };
}

bool Receiver::alive() const noexcept
{
    const auto t = lastHeard.load (std::memory_order_relaxed);
    return t >= 0 && nowMs() - t < 3000;
}

Info Receiver::info() const
{
    const std::lock_guard<std::mutex> guard (lock);
    return current;
}

bool Receiver::handle (const char* data, size_t size)
{
    std::string address;
    std::vector<Arg> a;
    int version = 0;
    if (! parse (data, size, address, a) || address.compare (0, 4, "/ml/") != 0 || a.size() < 2
        || ! integer (a, 0, 1, 1000, version) || version != protocolVersion || a[1].type == 's')
        return false;
    const int id = (int) (long long) std::fmod (a[1].number, 2147483647.0);

    const std::lock_guard<std::mutex> guard (lock);
    if (address == "/ml/key")
    {
        int mode = 0, root = 0, mask = 0;
        if (! integer (a, 2, 0, 1, mode) || ! integer (a, 3, 0, 11, root) || ! integer (a, 4, 1, 4095, mask) || (mask & 1) == 0)
            return false;
        packedKey.store (1u | (mode != 0 ? 2u : 0u) | ((uint32_t) root << 4) | ((uint32_t) mask << 8), std::memory_order_relaxed);
        current.scaleName = a.size() > 5 ? textOf (a[5]) : std::string();
    }
    else if (address == "/ml/tuning")
    {
        if (a.size() < 4 || a[2].type == 's' || a[2].number < 0.0 || a[2].number > 2000.0)
            return false;
        current.a4 = a[2].number;
        current.tuningName = textOf (a[3]);
    }
    else if (address == "/ml/song")
    {
        if (a.size() < 4)
            return false;
        current.songName = textOf (a[2]);
        current.songPath = textOf (a[3]);
    }
    else if (address == "/ml/scene")
    {
        int index = -1;
        if (a.size() < 4 || ! integer (a, 2, -1, 100000, index))
            return false;
        current.scene = index;
        current.sceneName = index < 0 ? std::string() : textOf (a[3]);
    }
    else if (address == "/ml/sections")
    {
        int revision = 0, kind = 0, total = 0, first = 0;
        if (! integer (a, 2, 0, 2147483647, revision) || ! integer (a, 3, 0, 1, kind) || ! integer (a, 4, 0, maxSections, total)
            || ! integer (a, 5, 0, maxSections, first) || (a.size() - 6) % 2 != 0 || (size_t) first + (a.size() - 6) / 2 > (size_t) total)
            return false;
        auto& p = pending[kind];
        if (p.revision != revision || p.total != total || p.id != id)
        {
            p = {};
            p.revision = revision;
            p.total = total;
            p.id = id;
            p.items.resize ((size_t) total);
            p.have.assign ((size_t) total, false);
        }
        for (size_t i = 6, n = (size_t) first; i < a.size(); i += 2, ++n)
        {
            p.items[n] = { textOf (a[i + 1]), a[i].number };
            if (! p.have[n])
            {
                p.have[n] = true;
                ++p.count;
            }
        }
        if (p.count == total)
            (kind == 0 ? current.locators : current.scenes) = p.items;
    }
    else
        return false;
    lastHeard.store (nowMs(), std::memory_order_relaxed);
    return true;
}
}
