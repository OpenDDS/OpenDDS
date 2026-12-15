/*
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#ifndef OPENDDS_DCPS_TRANSPORT_SHMEM_SHMEMDATALINK_H
#define OPENDDS_DCPS_TRANSPORT_SHMEM_SHMEMDATALINK_H

#include "Shmem_Export.h"
#include "ShmemAllocator.h"
#include "ShmemReceiveStrategy.h"
#include "ShmemReceiveStrategy_rch.h"
#include "ShmemSendStrategy.h"
#include "ShmemSendStrategy_rch.h"
#include "ShmemTransport_rch.h"

#include <dds/DCPS/GuidUtils.h>
#include <dds/DCPS/PeriodicEvent.h>
#include <dds/DCPS/transport/framework/DataLink.h>

#include <string>
#include <set>
#ifdef ACE_HAS_CPP11
#  include <atomic>
#endif

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

class ReceivedDataSample;

struct ShmemData {
  enum Status {
    Free = 0,
    InUse = 1,
    RecvDone = 2,
    EndOfAlloc = -1
  };

  /*
   * This is ACE_INT8 instead of Status to try to make the in-memory
   * representation independent of compiler/implementation decisions. We can't
   * guarantee that two processes running code built with different compilers
   * can communicate over shmem, but we'll try to support it when possible.
   */
  ACE_INT8 status_;
  char transport_header_[TRANSPORT_HDR_SERIALIZED_SZ];
  ACE_Based_Pointer_Basic<char> payload_;

  // status_ hands the header and payload between processes: release before
  // storing InUse or RecvDone, acquire after loading either.
  static void release_fence()
  {
#ifdef ACE_HAS_CPP11
    std::atomic_thread_fence(std::memory_order_release);
#elif defined __GNUC__
    __sync_synchronize();
#endif
  }

  static void acquire_fence()
  {
#ifdef ACE_HAS_CPP11
    std::atomic_thread_fence(std::memory_order_acquire);
#elif defined __GNUC__
    __sync_synchronize();
#endif
  }
};

class OpenDDS_Shmem_Export ShmemDataLink
  : public DataLink {
public:
  ShmemDataLink(const ShmemTransport_rch& transport);
  ~ShmemDataLink();

  bool open(const std::string& peer_address);

  int make_reservation(const GUID_t& remote_pub,
                       const GUID_t& local_sub,
                       const TransportReceiveListener_wrch& receive_listener,
                       bool reliable);

  int make_reservation(const GUID_t& remote_publication_id,
                       const GUID_t& local_subscription_id,
                       const TransportSendListener_wrch& send_listener,
                       bool reliable)
  {
    // avoid a warning due to overriding one overload of make_reservation() without the other
    return DataLink::make_reservation(remote_publication_id, local_subscription_id, send_listener, reliable);
  }

  void request_ack_received(ReceivedDataSample& sample);
  void stop_resend_association_msgs(const GUID_t& local, const GUID_t& remote);

  void control_received(ReceivedDataSample& sample);

  std::string local_address();
  std::string peer_address();
  pid_t peer_pid();

  ShmemAllocator* local_allocator();
  ShmemAllocator* peer_allocator();

  bool read() { return recv_strategy_->read(); }
  void signal_semaphore();
  ShmemTransport_rch transport() const;
  ShmemInst_rch config() const;

protected:
  ShmemSendStrategy_rch send_strategy_;
  ShmemReceiveStrategy_rch recv_strategy_;

  virtual void stop_i();

private:
  void send_association_msg(const GUID_t& local, const GUID_t& remote);
  void resend_association_msgs();

  std::string peer_address_;
  ShmemAllocator* peer_alloc_;
  bool peer_released_;
  ACE_Thread_Mutex peer_alloc_mutex_;
  EventDispatcher_rch event_dispatcher_;

  ACE_Thread_Mutex assoc_resends_mutex_;
  typedef std::set<GuidPair> AssocResends;
  AssocResends assoc_resends_;

  DCPS::PeriodicEvent_rch assoc_resends_event_;
};

} // namespace DCPS
} // namespace OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL

#ifdef __ACE_INLINE__
# include "ShmemDataLink.inl"
#endif  /* __ACE_INLINE__ */

#endif  /* OPENDDS_SHMEMDATALINK_H */
