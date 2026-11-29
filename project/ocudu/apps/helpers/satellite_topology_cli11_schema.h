// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include "ocudu/ran/ntn.h"
#include "ocudu/support/cli11_utils.h"

namespace ocudu {

inline void configure_cli11_satellite_context(CLI::App& app, satellite_context_t& sat_ctx)
{
  CLI::App* ntn_subcmd = add_subcommand(app, "ntn", "Satellite topology model parameters (NTN)")->configurable();

  add_option(*ntn_subcmd, "--sat_id", sat_ctx.sat_id, "Simulated satellite identifier (e.g. SAT-CU-01)")
      ->capture_default_str();

  static ecef_coordinates_t ecef_coords{};
  CLI::App* ephem_subcmd = add_subcommand(*ntn_subcmd, "ephemeris_info_ecef", "Satellite ephemeris in ECEF coordinates");
  add_option(*ephem_subcmd, "--pos_x", ecef_coords.position_x, "X Position of the satellite [m]")
      ->capture_default_str()
      ->check(CLI::Range(-43620761.6, 43620759.3));
  add_option(*ephem_subcmd, "--pos_y", ecef_coords.position_y, "Y Position of the satellite [m]")
      ->capture_default_str()
      ->check(CLI::Range(-43620761.6, 43620759.3));
  add_option(*ephem_subcmd, "--pos_z", ecef_coords.position_z, "Z Position of the satellite [m]")
      ->capture_default_str()
      ->check(CLI::Range(-43620761.6, 43620759.3));
  add_option(*ephem_subcmd, "--vel_x", ecef_coords.velocity_vx, "X Velocity of the satellite [m/s]")
      ->capture_default_str()
      ->check(CLI::Range(-7864.32, 7864.26));
  add_option(*ephem_subcmd, "--vel_y", ecef_coords.velocity_vy, "Y Velocity of the satellite [m/s]")
      ->capture_default_str()
      ->check(CLI::Range(-7864.32, 7864.26));
  add_option(*ephem_subcmd, "--vel_z", ecef_coords.velocity_vz, "Z Velocity of the satellite [m/s]")
      ->capture_default_str()
      ->check(CLI::Range(-7864.32, 7864.26));
  ephem_subcmd->parse_complete_callback([&sat_ctx]() {
    sat_ctx.ephemeris_info_ecef = ecef_coords;
  });

  CLI::App* isls_subcmd = add_subcommand(*ntn_subcmd, "ISLs", "Inter-satellite links (ISLs) topology configuration");
  add_option(*isls_subcmd, "--N", sat_ctx.isls.north.peer_sat_id, "North ISL neighbor satellite ID")
      ->capture_default_str();
  add_option(*isls_subcmd, "--N-Delay", sat_ctx.isls.north.delay_us, "North ISL delay in microseconds")
      ->capture_default_str()
      ->check(CLI::NonNegativeNumber);
  add_option(*isls_subcmd, "--E", sat_ctx.isls.east.peer_sat_id, "East ISL neighbor satellite ID")
      ->capture_default_str();
  add_option(*isls_subcmd, "--E-Delay", sat_ctx.isls.east.delay_us, "East ISL delay in microseconds")
      ->capture_default_str()
      ->check(CLI::NonNegativeNumber);
  add_option(*isls_subcmd, "--S", sat_ctx.isls.south.peer_sat_id, "South ISL neighbor satellite ID")
      ->capture_default_str();
  add_option(*isls_subcmd, "--S-Delay", sat_ctx.isls.south.delay_us, "South ISL delay in microseconds")
      ->capture_default_str()
      ->check(CLI::NonNegativeNumber);
  add_option(*isls_subcmd, "--W", sat_ctx.isls.west.peer_sat_id, "West ISL neighbor satellite ID")
      ->capture_default_str();
  add_option(*isls_subcmd, "--W-Delay", sat_ctx.isls.west.delay_us, "West ISL delay in microseconds")
      ->capture_default_str()
      ->check(CLI::NonNegativeNumber);
}

} // namespace ocudu

