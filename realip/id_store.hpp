#ifndef _NSTL_REALIP_ID_STORE
#define _NSTL_REALIP_ID_STORE 1

#include <chrono>
#include <map>
#include <string>
#include <shared_mutex>

namespace nstl::realip
{

class id_store
{
    using time_point = std::chrono::steady_clock::time_point;

    mutable std::shared_mutex _lock;
    std::map<std::string, time_point, std::less<>> _data;

public:
    id_store();
    ~id_store();

    id_store(const id_store& other_);
    id_store& operator=(const id_store& other_);
    id_store(id_store&& other_) noexcept;
    id_store& operator=(id_store&& other_) noexcept;

    bool push(std::string val_);
    bool empty() const;
    bool contains(std::string_view view_) const;
    bool erase(std::string_view view_);
    size_t erase(std::chrono::nanoseconds duration_);
};

} // namespace nstl::realip

#endif
