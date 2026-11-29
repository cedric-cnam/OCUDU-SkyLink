// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include "ocudu/ran/ntn.h"
#include <fmt/format.h>

namespace ocudu {

inline bool validate_satellite_context(const satellite_context_t& sat_ctx, const std::string& node_name)
{
  if (!sat_ctx.is_satellite_node()) {
    // If not a satellite node, ISLs shouldn't be defined with a peer
    if (sat_ctx.isls.has_active_isls()) {
      fmt::print("[{}] Warning: ISLs are defined but no sat_id is assigned for this node.\n", node_name);
    }
    return true;
  }

  bool valid = true;

  // Validate ISLs
  const auto check_isl = [&](const isl_link_config_t& link, const char* dir_name) {
    if (link.is_enabled()) {
      if (link.peer_sat_id == sat_ctx.sat_id) {
        fmt::print("[{}] Invalid ISL {}: Peer satellite ID '{}' cannot be identical to local satellite ID '{}' (self-loop).\n",
                   node_name, dir_name, link.peer_sat_id, sat_ctx.sat_id);
        valid = false;
      }
    }
  };

  check_isl(sat_ctx.isls.north, "North");
  check_isl(sat_ctx.isls.east, "East");
  check_isl(sat_ctx.isls.south, "South");
  check_isl(sat_ctx.isls.west, "West");

  return valid;
}

} // namespace ocudu

