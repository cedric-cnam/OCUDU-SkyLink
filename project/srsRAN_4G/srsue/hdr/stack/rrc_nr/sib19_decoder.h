// SIB19 NTN Decoder and Structured Logger for srsRAN_UE
// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#ifndef SRSRAN_SIB19_DECODER_H
#define SRSRAN_SIB19_DECODER_H

#include <cstdint>
#include <string>
#include "srsran/asn1/asn1_utils.h"
#include "srsran/srslog/srslog.h"

namespace srsue {

struct sib19_ta_info_t {
  bool     present                         = false;
  uint32_t ta_common                       = 0;
  bool     ta_common_drift_present         = false;
  int32_t  ta_common_drift                 = 0;
  bool     ta_common_drift_variant_present = false;
  uint16_t ta_common_drift_variant         = 0;
};

struct sib19_ephemeris_info_t {
  bool     present          = false;
  bool     is_ecef          = false;
  bool     is_orbital       = false;
  // ECEF Position & Velocity
  int32_t  pos_x            = 0;
  int32_t  pos_y            = 0;
  int32_t  pos_z            = 0;
  int32_t  vel_x            = 0;
  int32_t  vel_y            = 0;
  int32_t  vel_z            = 0;
  // Orbital parameters
  uint64_t semi_major_axis  = 0;
  uint32_t eccentricity    = 0;
  uint32_t periapsis       = 0;
  uint32_t longitude        = 0;
  int32_t  inclination      = 0;
  uint32_t mean_anomaly     = 0;
};

struct sib19_ntn_config_t {
  bool                    present                          = false;
  bool                    cell_specific_koffset_present    = false;
  uint16_t                cell_specific_koffset            = 0;
  bool                    ntn_ul_sync_validity_dur_present = false;
  std::string             ntn_ul_sync_validity_dur;
  sib19_ta_info_t         ta_info;
  sib19_ephemeris_info_t  ephemeris_info;
};

struct sib19_decoded_data_t {
  bool               received              = false;
  bool               decoded_successfully  = false;
  sib19_ntn_config_t ntn_config;
};

/// Attempts to decode SIB19 from a received BCCH-DL-SCH PDU and logs the extracted NTN fields.
/// Logging only: Does not apply NTN timing advance, Doppler compensation, or delay calculations.
bool decode_and_log_sib19_if_present(const uint8_t* pdu_bytes, uint32_t pdu_len, srslog::basic_logger& logger);

/// Decodes SIB19 data structure from bitstream reference
bool decode_sib19_payload_from_bref(asn1::cbit_ref& bref, sib19_decoded_data_t& data);

} // namespace srsue

#endif // SRSRAN_SIB19_DECODER_H
