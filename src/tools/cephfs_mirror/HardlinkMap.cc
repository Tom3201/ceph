// -*- mode:C++; tab-width:8; c-basic-offset:2; indent-tabs-mode:nil -*-
// vim: ts=8 sw=2 sts=2 expandtab

#include "HardlinkMap.h"

#include <iomanip>
#include <sstream>

#include "common/errno.h"
#include "include/stringify.h"

namespace cephfs {
namespace mirror {
namespace {

std::string escape_oid_component(std::string_view component) {
  std::ostringstream oss;
  oss << std::hex << std::uppercase << std::setfill('0');
  for (auto c : component) {
    const auto uc = static_cast<unsigned char>(c);
    if ((uc >= 'A' && uc <= 'Z') ||
        (uc >= 'a' && uc <= 'z') ||
        (uc >= '0' && uc <= '9') ||
        uc == '-' || uc == '_' || uc == '.') {
      oss << c;
    } else {
      oss << '%' << std::setw(2) << static_cast<unsigned>(uc);
    }
  }
  return oss.str();
}

} // anonymous namespace

HardlinkMap::HardlinkMap(uint64_t source_fscid, std::string peer_uuid,
                         std::string dir_root, uint64_t snap_id)
  : m_oid(make_oid(source_fscid, peer_uuid, dir_root, snap_id)) {
}

std::string HardlinkMap::make_oid(uint64_t source_fscid,
                                  std::string_view peer_uuid,
                                  std::string_view dir_root,
                                  uint64_t snap_id) {
  return "cephfs/mirror/hardlinks/v1/" + stringify(source_fscid) + "/" +
         escape_oid_component(peer_uuid) + "/" +
         escape_oid_component(dir_root) + "/" + stringify(snap_id);
}

int HardlinkMap::load(librados::IoCtx& ioctx) {
  bufferlist bl;
  int r = ioctx.read(m_oid, bl, 0, 0);
  if (r == -ENOENT) {
    return 0;
  }
  if (r < 0) {
    return r;
  }

  m_records.clear();
  auto p = bl.cbegin();
  try {
    ceph::decode(m_records, p);
  } catch (const ceph::buffer::error&) {
    return -EIO;
  }
  return 0;
}

int HardlinkMap::persist(librados::IoCtx& ioctx) const {
  bufferlist bl;
  ceph::encode(m_records, bl);
  return ioctx.write_full(m_oid, bl);
}

int HardlinkMap::remove(librados::IoCtx& ioctx) const {
  int r = ioctx.remove(m_oid);
  if (r == -ENOENT) {
    return 0;
  }
  return r;
}

std::optional<std::string> HardlinkMap::canonical(uint64_t source_ino) const {
  auto it = m_records.find(source_ino);
  if (it == m_records.end() || it->second.canonical_remote_path.empty()) {
    return std::nullopt;
  }
  return it->second.canonical_remote_path;
}

void HardlinkMap::set_canonical(uint64_t source_ino,
                                std::string_view remote_path) {
  auto path = std::string(remote_path);
  auto& record = m_records[source_ino];
  record.canonical_remote_path = path;
  record.remote_paths.emplace(std::move(path));
}

void HardlinkMap::add_path(uint64_t source_ino, std::string_view remote_path) {
  auto path = std::string(remote_path);
  auto& record = m_records[source_ino];
  if (record.canonical_remote_path.empty()) {
    record.canonical_remote_path = path;
  }
  record.remote_paths.emplace(std::move(path));
}

void HardlinkMap::remove_path(uint64_t source_ino, std::string_view remote_path) {
  auto it = m_records.find(source_ino);
  if (it == m_records.end()) {
    return;
  }

  auto& record = it->second;
  auto path = std::string(remote_path);
  record.remote_paths.erase(path);
  if (record.remote_paths.empty()) {
    m_records.erase(it);
    return;
  }

  if (record.canonical_remote_path == path) {
    record.canonical_remote_path = *record.remote_paths.begin();
  }
}

} // namespace mirror
} // namespace cephfs
