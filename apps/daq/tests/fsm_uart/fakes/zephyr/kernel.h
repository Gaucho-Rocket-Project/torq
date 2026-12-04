#pragma once
struct k_mutex {};
constexpr int K_FOREVER = -1;
inline int k_mutex_lock(k_mutex*, int) { return 0; }
inline int k_mutex_unlock(k_mutex*) { return 0; }
