#include "linden_common.h"
#include "bdobserverlist.h"
#include <memory>
#include <cstdio>
#include <cstdlib>

struct Observer
{
    LLRootHandle<Observer> registration{this};
    int calls = 0;
};

int main()
{
    BDObserverList<int, Observer> list;
    for (int i = 0; i < 10000; ++i)
    {
        Observer first, moved, removed, last;
        auto deleted = std::make_unique<Observer>();
        list.add(1, first.registration);
        list.add(1, first.registration);
        list.add(1, deleted->registration);
        list.add(1, moved.registration);
        list.add(1, removed.registration);
        list.add(1, last.registration);
        list.notify(1, [&](Observer& control)
        {
            ++control.calls;
            if (&control != &first) return;
            list.remove(1, &first);
            deleted.reset();
            list.remove(1, &removed);
            moved.registration.unbind();
            moved.registration.bind(&moved);
            list.add(2, moved.registration);
            list.notify(2, [](Observer& other) { ++other.calls; });
        });
        if (first.calls != 1 || removed.calls || moved.calls != 1 || last.calls != 1)
            std::abort();
        list.remove(1, &last);
        if (list.hasObservers(1)) std::abort();
    }
    if (list.hasObservers(2)) std::abort();
    std::puts("10000 observer lifetime and nested dispatch cycles passed");
}
