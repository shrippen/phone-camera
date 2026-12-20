#pragma once

#include <atomic>

namespace PhoneCamera {

// How many pictures are out at once, on any threads: past `most` there is no place for another.
//
//   take() ─► true: one is out ... back()
//          └► false: `most` are, nothing was taken
class PictureLimit
{
public:
    explicit PictureLimit(int most)
        : m_most(most)
    {
    }

    bool take()
    {
        if (m_out.fetch_add(1) < m_most) {
            return true;
        }
        m_out.fetch_sub(1);
        return false;
    }
    void back() { m_out.fetch_sub(1); }

private:
    const int m_most;
    std::atomic<int> m_out{0};
};

} // namespace PhoneCamera
