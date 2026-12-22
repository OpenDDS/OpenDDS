/*
 *
 *
 * Distributed under the OpenDDS License.
 * See: http://www.opendds.org/license.html
 */

#include "DCPS/DdsDcps_pch.h" //Only the _pch include should start with DCPS/

#include "ace/config.h"

#include "LinuxNetworkConfigMonitor.h"

#ifdef OPENDDS_LINUX_NETWORK_CONFIG_MONITOR

#include "ThreadStatusManager.h"
#include "Service_Participant.h"

#include <ace/Netlink_Addr.h>

#include <linux/rtnetlink.h>
#include <net/if.h>

OPENDDS_BEGIN_VERSIONED_NAMESPACE_DECL

namespace OpenDDS {
namespace DCPS {

const size_t MAX_NETLINK_MESSAGE_SIZE = 32*1024;

LinuxNetworkConfigMonitor::LinuxNetworkConfigMonitor(ReactorTask_rch reactor_task)
  : reactor_task_(reactor_task)
{}

bool LinuxNetworkConfigMonitor::open()
{
  RcHandle<OpenHandler> oh = make_rch<OpenHandler>(rchandle_from(this));
  reactor_task_->execute_or_enqueue(oh);
  return oh->wait();
}

bool LinuxNetworkConfigMonitor::OpenHandler::wait() const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  while (!done_) {
    condition_.wait(TheServiceParticipant->get_thread_status_manager());
  }
  return retval_;
}

void LinuxNetworkConfigMonitor::OpenHandler::execute(ReactorWrapper& reactor_wrapper)
{
  RcHandle<LinuxNetworkConfigMonitor> lncm = lncm_.lock();
  if (!lncm) {
    return;
  }
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  retval_ = lncm->open_i(reactor_wrapper);
  done_ = true;
  condition_.notify_all();
}

bool LinuxNetworkConfigMonitor::open_i(ReactorWrapper& reactor_wrapper)
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, socket_mutex_, false);

  // Listen to changes in links and IPV4 and IPV6 addresses.
  const pid_t pid = 0;
  ACE_Netlink_Addr addr;
  addr.set(pid, RTMGRP_NOTIFY | RTMGRP_LINK | RTMGRP_IPV4_IFADDR | RTMGRP_IPV6_IFADDR);
  if (socket_.open(addr, AF_NETLINK, NETLINK_ROUTE) != 0) {
#ifdef ACE_ANDROID
    if (log_level >= LogLevel::Warning) {
      ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: LinuxNetworkConfigMonitor::open_i: "
        "could not open Netlink socket "
        "(this is expected for API>=30, see Android section in the Developer's Guide)\n"));
    }
#else
    if (log_level >= LogLevel::Error) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::open_i: "
        "could not open Netlink socket: %m\n"));
    }
#endif
    return false;
  }

  if (socket_.enable(ACE_NONBLOCK) != 0) {
    if (log_level >= LogLevel::Error) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::open_i: could not set non-blocking: %m\n"));
    }
    return false;
  }

  struct {
    nlmsghdr header;
    rtgenmsg msg;
  } request;
  memset(&request, 0, sizeof(request));

  // Request a dump of the links.
  request.header.nlmsg_len = NLMSG_LENGTH(sizeof(request.msg));
  request.header.nlmsg_type = RTM_GETLINK;
  request.header.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
  request.header.nlmsg_pid = pid;
  request.msg.rtgen_family = AF_UNSPEC;

  if (socket_.send(&request, request.header.nlmsg_len, 0) != static_cast<ssize_t>(request.header.nlmsg_len)) {
    if (log_level >= LogLevel::Error) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::open_i: could not send request for links: %m\n"));
    }
    return false;
  }

  read_messages();

  // Request a dump of the addresses.
  request.header.nlmsg_len = NLMSG_LENGTH(sizeof(request.msg));
  request.header.nlmsg_type = RTM_GETADDR;
  request.header.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
  request.header.nlmsg_pid = pid;
  request.msg.rtgen_family = AF_UNSPEC;

  if (socket_.send(&request, request.header.nlmsg_len, 0) != static_cast<ssize_t>(request.header.nlmsg_len)) {
    if (log_level >= LogLevel::Error) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::open_i: could not send request for addresses: %m\n"));
    }
    return false;
  }

  read_messages();

  if (reactor_wrapper.register_handler(this, READ_MASK) != 0) {
    ACE_ERROR((LM_ERROR, ACE_TEXT("(%P|%t) ERROR: LinuxNetworkConfigMonitor::open_i: could not register for input: %m\n")));
  }

  return true;
}

bool LinuxNetworkConfigMonitor::close()
{
  RcHandle<CloseHandler> ch = make_rch<CloseHandler>(rchandle_from(this));
  reactor_task_->execute_or_enqueue(ch);
  return ch->wait();
}

bool LinuxNetworkConfigMonitor::CloseHandler::wait() const
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, mutex_, false);
  while (!done_) {
    condition_.wait(TheServiceParticipant->get_thread_status_manager());
  }
  return retval_;
}

void LinuxNetworkConfigMonitor::CloseHandler::execute(ReactorWrapper& reactor_wrapper)
{
  RcHandle<LinuxNetworkConfigMonitor> lncm = lncm_.lock();
  if (!lncm) {
    return;
  }
  ACE_GUARD(ACE_Thread_Mutex, g, mutex_);
  retval_ = lncm->close_i(reactor_wrapper);
  done_ = true;
  condition_.notify_all();
}

bool LinuxNetworkConfigMonitor::close_i(ReactorWrapper& reactor_wrapper)
{
  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, socket_mutex_, false);
  reactor_wrapper.remove_handler(this, READ_MASK);

  if (socket_.close() != 0) {
    if (log_level >= LogLevel::Error) {
      ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::close_i: could not close socket: %m\n"));
    }

    return false;
  }

  return true;
}

ACE_HANDLE LinuxNetworkConfigMonitor::get_handle() const
{
  return socket_.get_handle();
}

int LinuxNetworkConfigMonitor::handle_input(ACE_HANDLE)
{
  ThreadStatusManager::Event ev(TheServiceParticipant->get_thread_status_manager());

  ACE_GUARD_RETURN(ACE_Thread_Mutex, g, socket_mutex_, -1);
  read_messages();
  return 0;
}

void LinuxNetworkConfigMonitor::read_messages()
{
  char buffer[MAX_NETLINK_MESSAGE_SIZE];

  for (;;) {
    ssize_t buffer_length;
    {
      if (socket_.get_handle() == -1) {
        return;
      }
      buffer_length = socket_.recv(buffer, sizeof buffer, 0);
    }
    if (buffer_length < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        return;
      }
      if (log_level >= LogLevel::Error) {
        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::read_messages: could not recv: %m\n"));
      }
      return;
    } else if (buffer_length == 0) {
      return;
    }

// clang warns about alignment for code in NLMSG_NEXT and related macros
#ifdef __clang__
#pragma GCC diagnostic ignored "-Wcast-align"
#endif
    for (nlmsghdr* header = reinterpret_cast<nlmsghdr*>(buffer);
         buffer_length >= 0 && NLMSG_OK(header, static_cast<size_t>(buffer_length));
         header = NLMSG_NEXT(header, buffer_length)) {
      process_message(header);
    }
  }
}

void LinuxNetworkConfigMonitor::process_message(nlmsghdr* header)
{
  switch (header->nlmsg_type) {
  case NLMSG_ERROR:
    {
      const nlmsgerr* msg = reinterpret_cast<nlmsgerr*>(NLMSG_DATA(header));
      if (log_level >= LogLevel::Error) {
        ACE_ERROR((LM_ERROR, "(%P|%t) ERROR: LinuxNetworkConfigMonitor::process_message: NETLINK error: %C\n", strerror(-msg->error)));
      }
    }
    break;
  case RTM_NEWADDR:
  case RTM_DELADDR:
    {
      ifaddrmsg* msg = reinterpret_cast<ifaddrmsg*>(NLMSG_DATA(header));
      size_t address_length = 0;
      switch (msg->ifa_family) {
      case AF_INET:
        address_length = 4;
        break;
      case AF_INET6:
        address_length = 16;
        break;
      default:
        return;
      }
      unsigned int rta_length = IFA_PAYLOAD(header);
      const int address_length_int = static_cast<int>(address_length);
      const bool new_addr = header->nlmsg_type == RTM_NEWADDR;
      for (rtattr* attr = reinterpret_cast<rtattr*>(IFA_RTA(msg));
           RTA_OK(attr, rta_length);
           attr = RTA_NEXT(attr, rta_length)) {
        if (attr->rta_type == IFA_ADDRESS) {
          if (RTA_PAYLOAD(attr) != address_length) {
            if (log_level >= LogLevel::Warning) {
              ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: LinuxNetworkConfigMonitor::process_message: incorrect address byte count\n"));
            }
            return;
          }

          const char* addr_str = reinterpret_cast<const char*>(RTA_DATA(attr));
          const int ifa_index = static_cast<int>(msg->ifa_index);
          if (new_addr) {
            ACE_INET_Addr addr;
            addr.set_address(addr_str, address_length_int, 0);
            NetworkInterfaceMap::iterator pos = network_interface_map_.find(ifa_index);
            if (pos != network_interface_map_.end()) {
              const NetworkAddress na(addr);
              pos->second.addresses.insert(na);
              // Only publish the address if the interface is up. If it is down (e.g. at startup, before
              // the link is brought up), caching it is enough: the later RTM_NEWLINK that brings the
              // interface up rejoins the cached addresses. Publishing it here while down would make the
              // rejoin a no-op (set() deduplicates), so the transport would never bind once it came up.
              if (pos->second.is_up) {
                set(NetworkInterfaceAddress(pos->second.name, pos->second.can_multicast, na));
              }
            } else if (log_level >= LogLevel::Warning) {
              ACE_ERROR((LM_WARNING, "(%P|%t) WARNING: LinuxNetworkConfigMonitor::process_message: cannot find interface for address\n"));
            }
          } else {
            NetworkInterfaceMap::iterator pos = network_interface_map_.find(ifa_index);
            if (pos != network_interface_map_.end()) {
              ACE_INET_Addr addr;
              addr.set_address(addr_str, address_length_int, 0);
              const NetworkAddress na(addr);
              pos->second.addresses.erase(na);
              remove_address(pos->second.name, na);
            }
          }
        }
      }
    }
    break;
  case RTM_NEWLINK:
    {
      OPENDDS_STRING name;
      ifinfomsg* msg = reinterpret_cast<ifinfomsg*>(NLMSG_DATA(header));
      unsigned int rta_length = IFLA_PAYLOAD(header);
      for (rtattr* attr = reinterpret_cast<rtattr*>(IFLA_RTA(msg));
           RTA_OK(attr, rta_length);
           attr = RTA_NEXT(attr, rta_length)) {
        if (attr->rta_type == IFLA_IFNAME) {
          name = reinterpret_cast<const char*>(RTA_DATA(attr));
        }
      }

      const bool can_multicast = (msg->ifi_flags & (IFF_MULTICAST | IFF_LOOPBACK)) != 0;
      // IFF_RUNNING (carrier) is what actually toggles on a link flap; IFF_UP alone can stay set.
      const bool is_up = (msg->ifi_flags & (IFF_UP | IFF_RUNNING)) == (IFF_UP | IFF_RUNNING);

      NetworkInterfaceMap::iterator pos = network_interface_map_.find(msg->ifi_index);
      if (pos == network_interface_map_.end()) {
        network_interface_map_[msg->ifi_index] = NetworkInterface(name, can_multicast, is_up);
      } else if (pos->second.name != name) {
        // Renamed: start over as if it were a new interface.
        remove_interface(pos->second.name);
        network_interface_map_.erase(pos);
        network_interface_map_[msg->ifi_index] = NetworkInterface(name, can_multicast, is_up);
      } else {
        NetworkInterface& iface = pos->second;
        const bool went_down = iface.is_up && !is_up;
        const bool came_up = !iface.is_up && is_up;
        iface.can_multicast = can_multicast;
        iface.is_up = is_up;

        if (went_down) {
          remove_interface(iface.name);
        } else if (came_up) {
          // Rejoin cached addresses; the kernel won't re-announce them via RTM_NEWADDR
          // on a brief flap since they never actually left the interface.
          for (NetworkAddressSet::const_iterator ai = iface.addresses.begin(),
               alimit = iface.addresses.end(); ai != alimit; ++ai) {
            set(NetworkInterfaceAddress(iface.name, iface.can_multicast, *ai));
          }
        }
      }
    }
    break;
  case RTM_DELLINK:
    {
      ifinfomsg* msg = reinterpret_cast<ifinfomsg*>(NLMSG_DATA(header));
      NetworkInterfaceMap::iterator pos = network_interface_map_.find(msg->ifi_index);
      if (pos != network_interface_map_.end()) {
        remove_interface(pos->second.name);
        network_interface_map_.erase(pos);
      }
    }
    break;
  }
}

} // DCPS
} // OpenDDS

OPENDDS_END_VERSIONED_NAMESPACE_DECL

#endif // OPENDDS_LINUX_NETWORK_CONFIG_MONITOR
