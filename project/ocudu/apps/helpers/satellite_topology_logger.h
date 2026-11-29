// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include "ocudu/ran/ntn.h"
#include "ocudu/ocudulog/logger.h"
#include <cmath>
#include <fmt/format.h>

namespace ocudu {

inline void log_satellite_topology(ocudulog::basic_logger&    logger,
                                   const std::string&         node_name,
                                   const satellite_context_t& sat_ctx)
{
  if (!sat_ctx.is_satellite_node()) {
    logger.info("[{}] Operating as Ground / Terrestrial node (no sat_id configured).", node_name);
    return;
  }

  logger.info("============================================================");
  logger.info("[{}] SATELLITE TOPOLOGY INITIALIZED", node_name);
  logger.info("  Local Satellite ID: {}", sat_ctx.sat_id);

  if (sat_ctx.ephemeris_info_ecef.has_value()) {
    const auto& ecef = sat_ctx.ephemeris_info_ecef.value();
    double speed = std::sqrt(ecef.velocity_vx * ecef.velocity_vx +
                             ecef.velocity_vy * ecef.velocity_vy +
                             ecef.velocity_vz * ecef.velocity_vz);
    double altitude = std::sqrt(ecef.position_x * ecef.position_x +
                                ecef.position_y * ecef.position_y +
                                ecef.position_z * ecef.position_z) - 6371000.0;
    logger.info("  Orbit Ephemeris (ECEF):");
    logger.info("    Position: X={:.1f} m, Y={:.1f} m, Z={:.1f} m (Approx Alt: {:.1f} km)",
                ecef.position_x, ecef.position_y, ecef.position_z, altitude / 1000.0);
    logger.info("    Velocity: Vx={:.2f} m/s, Vy={:.2f} m/s, Vz={:.2f} m/s (Speed: {:.2f} m/s)",
                ecef.velocity_vx, ecef.velocity_vy, ecef.velocity_vz, speed);
  } else {
    logger.info("  Orbit Ephemeris: Not configured (stationary / ground model)");
  }

  logger.info("  Configured Inter-Satellite Links (ISLs):");
  const auto log_link = [&](isl_direction dir, const isl_link_config_t& link) {
    const char* dir_str = to_string(dir);
    if (link.is_enabled()) {
      logger.info("    - Direction {:<5}: Peer Satellite='{}', Delay={} us ({:.3f} ms) [ENABLED]",
                  dir_str, link.peer_sat_id, link.delay_us, link.delay_us / 1000.0);
    } else {
      logger.info("    - Direction {:<5}: [DISABLED / NO LINK]", dir_str);
    }
  };

  log_link(isl_direction::north, sat_ctx.isls.north);
  log_link(isl_direction::east, sat_ctx.isls.east);
  log_link(isl_direction::south, sat_ctx.isls.south);
  log_link(isl_direction::west, sat_ctx.isls.west);
  logger.info("============================================================");
}

} // namespace ocudu
