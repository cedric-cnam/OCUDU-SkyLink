// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include "ocudu/ran/ntn.h"
#include <yaml-cpp/yaml.h>

namespace ocudu {

inline void fill_satellite_context_in_yaml_schema(YAML::Node& node, const satellite_context_t& sat_ctx)
{
  if (!sat_ctx.is_satellite_node()) {
    return;
  }

  YAML::Node ntn_node;
  ntn_node["sat_id"] = sat_ctx.sat_id;

  if (sat_ctx.ephemeris_info_ecef.has_value()) {
    YAML::Node ephem_node;
    const auto& ephem = sat_ctx.ephemeris_info_ecef.value();
    ephem_node["pos_x"] = ephem.position_x;
    ephem_node["pos_y"] = ephem.position_y;
    ephem_node["pos_z"] = ephem.position_z;
    ephem_node["vel_x"] = ephem.velocity_vx;
    ephem_node["vel_y"] = ephem.velocity_vy;
    ephem_node["vel_z"] = ephem.velocity_vz;
    ntn_node["ephemeris_info_ecef"] = ephem_node;
  }

  if (sat_ctx.isls.has_active_isls() || !sat_ctx.sat_id.empty()) {
    YAML::Node isls_node;
    isls_node["N"]       = sat_ctx.isls.north.peer_sat_id;
    isls_node["N-Delay"] = sat_ctx.isls.north.delay_us;
    isls_node["E"]       = sat_ctx.isls.east.peer_sat_id;
    isls_node["E-Delay"] = sat_ctx.isls.east.delay_us;
    isls_node["S"]       = sat_ctx.isls.south.peer_sat_id;
    isls_node["S-Delay"] = sat_ctx.isls.south.delay_us;
    isls_node["W"]       = sat_ctx.isls.west.peer_sat_id;
    isls_node["W-Delay"] = sat_ctx.isls.west.delay_us;
    ntn_node["ISLs"]     = isls_node;
  }

  node["ntn"] = ntn_node;
}

} // namespace ocudu

