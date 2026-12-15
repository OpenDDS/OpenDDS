#ifndef OPENDDS_RTPSRELAYLIB_PARTITION_INDEX_H
#define OPENDDS_RTPSRELAYLIB_PARTITION_INDEX_H

#include "Name.h"
#include "Utility.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>
#include <unordered_map>

namespace RtpsRelay {

struct GuidToParticipantGuid {
  OpenDDS::DCPS::GUID_t operator()(const OpenDDS::DCPS::GUID_t& x) const
  {
    return OpenDDS::DCPS::make_part_guid(x);
  }
};

struct Identity {
  std::string operator()(const std::string& x) const
  {
    return x;
  }
};


template<typename T, typename Transformer>
class TrieNode {
public:
  using NodePtr = std::shared_ptr<TrieNode>;
  using Value = typename T::value_type;

  static size_t insert(NodePtr node, const Name& name, const Value& guid)
  {
    size_t nodes_added = 0;
    for (const auto& atom : name) {
      const auto iter = node->children_.find(atom);
      if (iter == node->children_.end()) {
        NodePtr child = std::make_shared<TrieNode>();
        node->children_[atom] = child;
        node = std::move(child);
        ++nodes_added;
      } else {
        node = iter->second;
      }
    }

    node->guids_.insert(guid);
    return nodes_added;
  }

  static size_t remove(NodePtr node, const Name& name, const Value& guid)
  {
    return remove(std::move(node), name.begin(), name.end(), guid);
  }

  bool empty() const
  {
    return guids_.empty() && children_.empty();
  }

  static void lookup(NodePtr node, const Name& name, T& guids)
  {
    Lookup lookup(name, guids);
    if (name.is_literal()) {
      lookup_literal(node.get(), name.begin(), false, false, lookup);
    } else {
      lookup_pattern(node.get(), name.begin(), lookup);
    }
  }

private:
  using ChildrenType = std::unordered_map<Atom, NodePtr, AtomHash>;
  ChildrenType children_;
  T guids_;

  // One lookup's state.  A state (node, position in the name) can only be
  // reached more than one way once a path has passed two different globs.
  // After that, and after enough visits that ordinary lookups don't pay for
  // it, record each visited node's states as bits.
  class Lookup {
  public:
    Lookup(const Name& name, T& result)
      : end(name.end())
      , first_glob(std::find_if(name.begin(), name.end(),
                                [](const Atom& atom) { return atom.kind() == Atom::ANY_SEQUENCE; }))
      , guids(result)
      , words_per_node_((2 * static_cast<std::size_t>(std::distance(name.begin(), name.end())) + 2 + 63) / 64)
      , armed_(false)
      , active_(false)
      , visits_(0)
      , used_(0)
    {}

    const Name::const_iterator end;
    const Name::const_iterator first_glob;
    T& guids;

    void arm() { armed_ = true; }

    bool first_visit(const TrieNode* node, Name::const_iterator begin, bool glob_only)
    {
      if (!active_) {
        if (!armed_ || ++visits_ < unrecorded_visits) {
          return true;
        }
        active_ = true;
      }
      return record(node, begin, glob_only);
    }

  private:
    bool record(const TrieNode* node, Name::const_iterator begin, bool glob_only)
    {
      const std::size_t i = 2 * static_cast<std::size_t>(std::distance(begin, end)) + static_cast<std::size_t>(glob_only);
      const std::size_t word = offset(node) + i / 64;
      const std::uint64_t bit = std::uint64_t(1) << (i % 64);
      const bool first = !(bits_[word] & bit);
      bits_[word] |= bit;
      return first;
    }

    struct Slot {
      const TrieNode* node = nullptr;
      std::size_t offset = 0;
    };

    std::size_t offset(const TrieNode* node)
    {
      if (2 * (used_ + 1) > slots_.size()) {
        grow();
      }
      const std::size_t mask = slots_.size() - 1;
      for (std::size_t s = hash(node) & mask;; s = (s + 1) & mask) {
        if (slots_[s].node == node) {
          return slots_[s].offset;
        }
        if (!slots_[s].node) {
          slots_[s].node = node;
          slots_[s].offset = bits_.size();
          bits_.resize(bits_.size() + words_per_node_);
          ++used_;
          return slots_[s].offset;
        }
      }
    }

    void grow()
    {
      std::vector<Slot> old(std::max<std::size_t>(64, 2 * slots_.size()));
      old.swap(slots_);
      const std::size_t mask = slots_.size() - 1;
      for (const auto& slot : old) {
        if (slot.node) {
          std::size_t s = hash(slot.node) & mask;
          while (slots_[s].node) {
            s = (s + 1) & mask;
          }
          slots_[s] = slot;
        }
      }
    }

    static std::size_t hash(const TrieNode* node)
    {
      std::uint64_t h = reinterpret_cast<std::uintptr_t>(node);
      h ^= h >> 33;
      h *= 0xff51afd7ed558ccdULL;
      h ^= h >> 33;
      return static_cast<std::size_t>(h);
    }

    static const std::size_t unrecorded_visits = 4096;
    const std::size_t words_per_node_;
    bool armed_;
    bool active_;
    std::size_t visits_;
    std::size_t used_;
    std::vector<Slot> slots_;
    std::vector<std::uint64_t> bits_;
  };

  static void insert_guids(const TrieNode* node, T& guids)
  {
    std::transform(node->guids_.begin(), node->guids_.end(), std::inserter(guids, guids.begin()), Transformer());
  }

  /// after_glob: the path to node has a glob other than the one glob_only is in
  static void lookup_literal(const TrieNode* node,
                             Name::const_iterator begin,
                             bool glob_only,
                             bool after_glob,
                             Lookup& lookup)
  {
    if (!lookup.first_visit(node, begin, glob_only)) {
      return;
    }

    if (begin == lookup.end) {
      // With glob_only, a glob child of node matched the rest of the name
      if (!glob_only) {
        insert_guids(node, lookup.guids);
      }
      lookup_globs(node, lookup.guids);
      return;
    }

    const auto& atom = *begin;

    for (const auto& pos : node->children_) {
      switch (pos.first.kind()) {
      case Atom::CHARACTER:
        if (!glob_only && pos.first == atom) {
          lookup_literal(pos.second.get(), std::next(begin), false, after_glob, lookup);
        }
        break;
      case Atom::CHARACTER_CLASS:
        if (!glob_only && pos.first.matches(atom.character())) {
          lookup_literal(pos.second.get(), std::next(begin), false, after_glob, lookup);
        }
        break;
      case Atom::ANY_CHARACTER:
        if (!glob_only) {
          lookup_literal(pos.second.get(), std::next(begin), false, after_glob, lookup);
        }
        break;
      case Atom::ANY_SEQUENCE:
        if (after_glob) {
          lookup.arm();
        }
        // Glob consumes character and remains.
        lookup_literal(node, std::next(begin), true, after_glob, lookup);
        // Glob matches no characters.
        lookup_literal(pos.second.get(), begin, false, true, lookup);
        break;
      }
    }
  }

  static void lookup_globs(const TrieNode* node, T& guids)
  {
    for (const auto& pos : node->children_) {
      if (pos.first.kind() == Atom::ANY_SEQUENCE) {
        insert_guids(pos.second.get(), guids);
        lookup_globs(pos.second.get(), guids);
      }
    }
  }

  static void lookup_pattern(const TrieNode* node,
                             Name::const_iterator begin,
                             Lookup& lookup)
  {
    if (!lookup.first_visit(node, begin, false)) {
      return;
    }

    if (begin == lookup.end) {
      insert_guids(node, lookup.guids);
      return;
    }

    const auto& atom = *begin;

    switch (atom.kind()) {
    case Atom::CHARACTER:
      {
        const auto pos = node->children_.find(atom);
        if (pos != node->children_.end()) {
          lookup_pattern(pos->second.get(), std::next(begin), lookup);
        }
      }
      break;
    case Atom::CHARACTER_CLASS:
      for (const auto& p : node->children_) {
        if (p.first.kind() == Atom::CHARACTER && atom.matches(p.first.character())) {
          lookup_pattern(p.second.get(), std::next(begin), lookup);
        }
      }
      break;
    case Atom::ANY_CHARACTER:
      for (const auto& p : node->children_) {
        if (p.first.kind() == Atom::CHARACTER) {
          lookup_pattern(p.second.get(), std::next(begin), lookup);
        }
      }
      break;
    case Atom::ANY_SEQUENCE:
      if (begin != lookup.first_glob) {
        lookup.arm();
      }
      // Glob consumes character and remains.
      for (const auto& p : node->children_) {
        if (p.first.kind() == Atom::CHARACTER) {
          lookup_pattern(p.second.get(), begin, lookup);
        }
      }
      // Glob matches no characters.
      lookup_pattern(node, std::next(begin), lookup);
      break;
    }
  }

  static size_t remove(NodePtr node,
                       Name::const_iterator begin,
                       Name::const_iterator end,
                       const Value& guid)
  {
    if (begin == end) {
      node->guids_.erase(guid);
      return 0;
    }

    size_t nodes_removed = 0;
    const auto& atom = *begin;
    const auto pos = node->children_.find(atom);
    if (pos != node->children_.end()) {
      nodes_removed += remove(pos->second, std::next(begin), end, guid);
      if (pos->second->empty()) {
        node->children_.erase(pos);
        ++nodes_removed;
      }
    }
    return nodes_removed;
  }
};

template <typename T, typename Transformer>
class PartitionIndex {
public:
  using TrieNodeT = TrieNode<T, Transformer>;
  using Value = typename T::value_type;

  PartitionIndex()
    : root_(std::make_shared<TrieNodeT>())
    , size_(1u)
  {}

  size_t cache_size() const { return cache_.size(); }
  size_t size() const { return size_; }

  void insert(const std::string& name, const Value& guid)
  {
    size_ += TrieNodeT::insert(root_, Name(name), guid);
    cache_.clear();
  }

  void remove(const std::string& name, const Value& guid)
  {
    size_ -= TrieNodeT::remove(root_, Name(name), guid);
    cache_.clear();
  }

  /// If 'allowed' is not nullptr, entries inserted into 'guids' must be in 'allowed'
  void lookup(const std::string& name, T& guids, const T* allowed = nullptr) const
  {
    LimitedInserter inserter(guids, allowed);
    const auto pos = cache_.find(name);
    if (pos != cache_.end()) {
      inserter.insert(pos->second.begin(), pos->second.end());
      return;
    }
    T& cache_temp = cache_[name];
    TrieNodeT::lookup(root_, Name(name), cache_temp);
    inserter.insert(cache_temp.begin(), cache_temp.end());
  }

  class LimitedInserter {
  public:
    LimitedInserter(T& output, const T* limits)
      : output_(output)
      , limits_(limits)
    {}

    void insert(const typename T::const_iterator& begin, const typename T::const_iterator& end)
    {
      if (limits_) {
        for (auto iter = begin; iter != end; ++iter) {
          if (limits_->count(*iter)) {
            output_.insert(*iter);
          }
        }
      } else {
        output_.insert(begin, end);
      }
    }

  private:
    T& output_;
    const T* limits_;
  };

private:
  typename TrieNodeT::NodePtr root_;
  size_t size_;
  using Cache = std::unordered_map<std::string, T>;
  mutable Cache cache_;
};

}

#endif // RTPSRELAY_PARTITION_INDEX_H_
