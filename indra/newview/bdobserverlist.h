#pragma once

#include "llhandle.h"
#include <map>
#include <vector>

// UI-thread registrations. Callbacks can synchronously delete, unregister or
// rebind other controls. Never retain a container iterator across a callback.
template<class Key, class Observer>
class BDObserverList
{
    using Handle = LLHandle<Observer>;
    std::multimap<Key, Handle> entries;

public:
    void clear() { entries.clear(); }

    void remove(const Key& key, const Observer* observer)
    {
        auto range = entries.equal_range(key);
        for (auto it = range.first; it != range.second;)
        {
            if (it->second.isDead() || it->second.get() == observer)
                it = entries.erase(it);
            else
                ++it;
        }
    }

    void add(const Key& key, const Handle& handle)
    {
        remove(key, handle.get());
        entries.emplace(key, handle);
    }

    bool hasObservers(const Key& key)
    {
        remove(key, nullptr);
        return entries.find(key) != entries.end();
    }

    template<class Callback>
    void notify(const Key& key, Callback callback)
    {
        std::vector<Handle> snapshot;
        auto range = entries.equal_range(key);
        for (auto it = range.first; it != range.second;)
        {
            if (it->second.isDead())
                it = entries.erase(it);
            else
                snapshot.push_back((it++)->second);
        }
        for (const auto& handle : snapshot)
        {
            auto* observer = handle.get();
            if (!observer) continue;
            auto current = entries.equal_range(key);
            for (auto it = current.first; it != current.second; ++it)
            {
                if (it->second == handle)
                {
                    callback(*observer);
                    break;
                }
            }
        }
    }
};
