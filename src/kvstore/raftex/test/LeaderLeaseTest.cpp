/* Copyright (c) 2026 vesoft inc. All rights reserved.
 *
 * This source code is licensed under Apache 2.0 License.
 */

#include <gtest/gtest.h>

#include "kvstore/raftex/LeaderLease.h"

namespace nebula {
namespace raftex {
namespace {

TEST(LeaderLeaseTest, LeaseCountsFromSendAndExpiresAtBoundary) {
  const auto interval = LeaderLease::intervalUs(30);
  EXPECT_EQ(30000000, interval);
  EXPECT_EQ(4294967295000000LL, LeaderLease::intervalUs(4294967295U));
  const LeaderLease empty;
  EXPECT_FALSE(empty.validAt(0, 0, interval));
  const LeaderLease lease{7, 1000000, 4000000};
  EXPECT_TRUE(lease.canReplace(empty, 7, interval));
  EXPECT_TRUE(lease.validAt(7, 4000000, interval));
  EXPECT_TRUE(lease.validAt(7, 30999999, interval));
  EXPECT_FALSE(lease.validAt(7, 31000000, interval));
  EXPECT_FALSE(lease.validAt(7, 31000001, interval));
  EXPECT_FALSE(lease.validAt(7, 4000000, 0));
  EXPECT_FALSE(lease.validAt(8, 4000000, interval));
}

TEST(LeaderLeaseTest, InvalidTimesAndStaleRepliesDoNotRenew) {
  const LeaderLease previous{7, 100, 120};
  const LeaderLease reversed{7, 150, 149};
  const LeaderLease oldRequest{7, 99, 140};
  const LeaderLease earlierAck{7, 110, 119};
  const LeaderLease staleTerm{6, 130, 140};
  const LeaderLease atLimit{7, 140, 240};
  const LeaderLease tooSlow{7, 140, 241};
  EXPECT_EQ(-1, LeaderLease::elapsedUs(149, 150));
  EXPECT_EQ(-1, LeaderLease::elapsedUs(1, -1));
  EXPECT_FALSE(previous.validAt(7, 119, 100));
  EXPECT_FALSE(reversed.canReplace(previous, 7, 100));
  EXPECT_FALSE(oldRequest.canReplace(previous, 7, 100));
  EXPECT_FALSE(earlierAck.canReplace(previous, 7, 100));
  EXPECT_FALSE(staleTerm.canReplace(previous, 7, 100));
  EXPECT_FALSE(atLimit.canReplace(previous, 7, 100));
  EXPECT_FALSE(tooSlow.canReplace(previous, 7, 100));
  EXPECT_FALSE(tooSlow.validAt(7, 241, 100));
}

TEST(LeaderLeaseTest, LaterSendExtendsLeaseAndResetDropsPreviousTerm) {
  const LeaderLease first{7, 100, 120};
  const LeaderLease next{7, 150, 190};
  ASSERT_TRUE(next.canReplace(first, 7, 100));
  EXPECT_FALSE(first.validAt(7, 200, 100));
  EXPECT_TRUE(next.validAt(7, 200, 100));
  EXPECT_FALSE(next.validAt(7, 250, 100));
  EXPECT_FALSE(next.validAt(8, 200, 100));

  const LeaderLease reset;
  EXPECT_FALSE(reset.validAt(8, 200, 100));
  EXPECT_FALSE(next.canReplace(reset, 8, 100));
  const LeaderLease newTerm{8, 200, 210};
  EXPECT_TRUE(newTerm.canReplace(reset, 8, 100));
}

TEST(LeaderLeaseTest, SamplingBeforeLockCanMisjudgeExpiryAndRenewal) {
  const LeaderLease previous{7, 100, 120};
  const LeaderLease renewed{7, 180, 195};
  const int64_t beforeLock = 190;
  const int64_t afterLock = 200;
  const int64_t interval = 100;

  // The previous lease expires while the caller is waiting for the lock.
  EXPECT_TRUE(previous.validAt(7, beforeLock, interval));
  EXPECT_FALSE(previous.validAt(7, afterLock, interval));

  // A concurrent acknowledgement can also be newer than the early sample.
  ASSERT_TRUE(renewed.canReplace(previous, 7, interval));
  EXPECT_FALSE(renewed.validAt(7, beforeLock, interval));
  EXPECT_TRUE(renewed.validAt(7, afterLock, interval));
}

}  // namespace
}  // namespace raftex
}  // namespace nebula
