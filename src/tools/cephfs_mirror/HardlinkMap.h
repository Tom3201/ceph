// -*- mode:C++; tab-width:8; c-basic-offset:2; indent-tabs-mode:nil -*-
// vim: ts=8 sw=2 sts=2 expandtab

#ifndef CEPHFS_MIRROR_HARDLINK_MAP_H
#define CEPHFS_MIRROR_HARDLINK_MAP_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "include/encoding.h"
#include "include/rados/librados.hpp"

namespace cephfs {
namespace mirror {

struct HardlinkRecord {
  std::string canonical_remote_path;
  std::set<std::string> remote_paths;

  void encode(bufferlist& bl) const {
    ENCODE_START(1, 1, bl);
    ceph::encode(canonical_remote_path, bl);
    ceph::encode(remote_paths, bl);
    ENCODE_FINISH(bl);
  }

  void decode(bufferlist::const_iterator& p) {
    DECODE_START(1, p);
    ceph::decode(canonical_remote_path, p);
    ceph::decode(remote_paths, p);
    DECODE_FINISH(p);
  }
};
WRITE_CLASS_ENCODER(HardlinkRecord)

class HardlinkMap {
public:
  HardlinkMap(uint64_t source_fscid, std::string peer_uuid,
              std::string dir_root, uint64_t snap_id);

  static std::string make_oid(uint64_t source_fscid, std::string_view peer_uuid,
                              std::string_view dir_root, uint64_t snap_id);

  int load(librados::IoCtx& ioctx);
  int persist(librados::IoCtx& ioctx) const;
  int remove(librados::IoCtx& ioctx) const;

  std::optional<std::string> canonical(uint64_t source_ino) const;
  void set_canonical(uint64_t source_ino, std::string_view remote_path);
  void add_path(uint64_t source_ino, std::string_view remote_path);
  void remove_path(uint64_t source_ino, std::string_view remote_path);

private:
  std::string m_oid;
  std::map<uint64_t, HardlinkRecord> m_records;
};

} // namespace mirror
} // namespace cephfs

#endif // CEPHFS_MIRROR_HARDLINK_MAP_H
