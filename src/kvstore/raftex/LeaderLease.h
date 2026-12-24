/* Copyright (c) 2026 vesoft inc. All rights reserved.
 *
 * This source code is licensed under Apache 2.0 License.
 */

#ifndef KVSTORE_RAFTEX_LEADERLEASE_H_
#define KVSTORE_RAFTEX_LEADERLEASE_H_

#include <chrono>
#include <cstdint>

#include "common/thrift/ThriftTypes.h"

namespace nebula {
namespace raftex {

// One quorum-confirmed request. All timestamps are local steady-clock microseconds.
// RaftPart protects the current record with raftLock_ and resets it upon election.
struct LeaderLease {
  TermID term{0};
  int64_t sentUs{-1};
  int64_t ackUs{-1};

  static int64_t nowUs() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }

  static int64_t intervalUs(uint32_t seconds) {
    return static_cast<int64_t>(seconds) * 1000000;
  }

  // Negative means there is no usable interval. Check ordering before subtracting.
  static int64_t elapsedUs(int64_t now, int64_t start) {
    return start >= 0 && now >= start ? now - start : -1;
  }

  bool validAt(TermID currentTerm, int64_t now, int64_t interval) const {
    // now - ack < interval - (ack - sent) is equivalent to now - sent < interval.
    // Count RPC and commit time against the lease without subtracting from its limit.
    return term == currentTerm && sentUs >= 0 && ackUs >= sentUs && now >= ackUs &&
           now - sentUs < interval;
  }

  bool canReplace(const LeaderLease& previous, TermID currentTerm, int64_t interval) const {
    // A late response to an earlier request must not move the lease backwards.
    return validAt(currentTerm, ackUs, interval) && sentUs >= previous.sentUs &&
           ackUs >= previous.ackUs;
  }
};

}  // namespace raftex
}  // namespace nebula
#endif  // KVSTORE_RAFTEX_LEADERLEASE_H_
