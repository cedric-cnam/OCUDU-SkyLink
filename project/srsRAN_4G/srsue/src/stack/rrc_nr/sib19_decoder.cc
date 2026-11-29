// SIB19 NTN Decoder and Structured Logger for srsRAN_UE
// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#include "srsue/hdr/stack/rrc_nr/sib19_decoder.h"
#include <iomanip>
#include <sstream>

namespace srsue {

using namespace asn1;

bool decode_sib19_payload_from_bref(cbit_ref& bref, sib19_decoded_data_t& data)
{
  bool ext = false;
  bref.unpack(ext, 1);

  bool ntn_cfg_present = false;
  if (bref.unpack(ntn_cfg_present, 1) != SRSASN_SUCCESS) {
    return false;
  }
  bool t_service_present = false;
  if (bref.unpack(t_service_present, 1) != SRSASN_SUCCESS) {
    return false;
  }
  bool ref_loc_present = false;
  if (bref.unpack(ref_loc_present, 1) != SRSASN_SUCCESS) {
    return false;
  }
  bool dist_thresh_present = false;
  if (bref.unpack(dist_thresh_present, 1) != SRSASN_SUCCESS) {
    return false;
  }
  bool neigh_list_present = false;
  if (bref.unpack(neigh_list_present, 1) != SRSASN_SUCCESS) {
    return false;
  }
  bool late_ext_present = false;
  if (bref.unpack(late_ext_present, 1) != SRSASN_SUCCESS) {
    return false;
  }

  if (ntn_cfg_present) {
    data.ntn_config.present = true;
    bool ntn_ext = false;
    bref.unpack(ntn_ext, 1);

    bool epoch_time_present = false;
    bref.unpack(epoch_time_present, 1);
    bool sync_dur_present = false;
    bref.unpack(sync_dur_present, 1);
    bool koffset_present = false;
    bref.unpack(koffset_present, 1);
    bool kmac_present = false;
    bref.unpack(kmac_present, 1);
    bool ta_info_present = false;
    bref.unpack(ta_info_present, 1);
    bool pol_dl_present = false;
    bref.unpack(pol_dl_present, 1);
    bool pol_ul_present = false;
    bref.unpack(pol_ul_present, 1);
    bool ephemeris_present = false;
    bref.unpack(ephemeris_present, 1);
    bool ta_report_present = false;
    bref.unpack(ta_report_present, 1);

    if (epoch_time_present) {
      uint16_t sfn = 0;
      uint8_t sub_frame = 0;
      unpack_integer(sfn, bref, (uint16_t)0u, (uint16_t)1023u);
      unpack_integer(sub_frame, bref, (uint8_t)0u, (uint8_t)9u);
    }

    if (sync_dur_present) {
      uint32_t dur_idx = 0;
      unpack_integer(dur_idx, bref, 0u, 15u);
      static const char* dur_names[] = {
        "s5", "s10", "s15", "s20", "s25", "s30", "s35", "s40",
        "s45", "s50", "s55", "s60", "s120", "s180", "s240", "s900"
      };
      data.ntn_config.ntn_ul_sync_validity_dur_present = true;
      if (dur_idx < 16) {
        data.ntn_config.ntn_ul_sync_validity_dur = dur_names[dur_idx];
      }
    }

    if (koffset_present) {
      data.ntn_config.cell_specific_koffset_present = true;
      unpack_integer(data.ntn_config.cell_specific_koffset, bref, (uint16_t)1u, (uint16_t)1023u);
    }

    if (kmac_present) {
      uint16_t kmac = 0;
      unpack_integer(kmac, bref, (uint16_t)1u, (uint16_t)512u);
    }

    if (ta_info_present) {
      data.ntn_config.ta_info.present = true;
      bool drift_present = false;
      bool variant_present = false;
      bref.unpack(drift_present, 1);
      bref.unpack(variant_present, 1);

      unpack_integer(data.ntn_config.ta_info.ta_common, bref, (uint32_t)0u, (uint32_t)66485757u);
      if (drift_present) {
        data.ntn_config.ta_info.ta_common_drift_present = true;
        unpack_integer(data.ntn_config.ta_info.ta_common_drift, bref, (int32_t)-257303, (int32_t)257303);
      }
      if (variant_present) {
        data.ntn_config.ta_info.ta_common_drift_variant_present = true;
        unpack_integer(data.ntn_config.ta_info.ta_common_drift_variant, bref, (uint16_t)0u, (uint16_t)28949u);
      }
    }

    if (pol_dl_present) {
      uint32_t pol_dl = 0;
      unpack_integer(pol_dl, bref, 0u, 2u);
    }
    if (pol_ul_present) {
      uint32_t pol_ul = 0;
      unpack_integer(pol_ul, bref, 0u, 2u);
    }

    if (ephemeris_present) {
      data.ntn_config.ephemeris_info.present = true;
      uint32_t choice = 0;
      unpack_integer(choice, bref, 0u, 1u);
      if (choice == 0) {
        data.ntn_config.ephemeris_info.is_ecef = true;
        unpack_integer(data.ntn_config.ephemeris_info.pos_x, bref, (int32_t)-33554432, (int32_t)33554431);
        unpack_integer(data.ntn_config.ephemeris_info.pos_y, bref, (int32_t)-33554432, (int32_t)33554431);
        unpack_integer(data.ntn_config.ephemeris_info.pos_z, bref, (int32_t)-33554432, (int32_t)33554431);
        unpack_integer(data.ntn_config.ephemeris_info.vel_x, bref, (int32_t)-131072, (int32_t)131071);
        unpack_integer(data.ntn_config.ephemeris_info.vel_y, bref, (int32_t)-131072, (int32_t)131071);
        unpack_integer(data.ntn_config.ephemeris_info.vel_z, bref, (int32_t)-131072, (int32_t)131071);
      } else {
        data.ntn_config.ephemeris_info.is_orbital = true;
        unpack_integer(data.ntn_config.ephemeris_info.semi_major_axis, bref, (uint64_t)0u, (uint64_t)8589934591u);
        unpack_integer(data.ntn_config.ephemeris_info.eccentricity, bref, (uint32_t)0u, (uint32_t)1048575u);
        unpack_integer(data.ntn_config.ephemeris_info.periapsis, bref, (uint32_t)0u, (uint32_t)268435455u);
        unpack_integer(data.ntn_config.ephemeris_info.longitude, bref, (uint32_t)0u, (uint32_t)268435455u);
        unpack_integer(data.ntn_config.ephemeris_info.inclination, bref, (int32_t)-67108864, (int32_t)67108863);
        unpack_integer(data.ntn_config.ephemeris_info.mean_anomaly, bref, (uint32_t)0u, (uint32_t)268435455u);
      }
    }
  }

  data.decoded_successfully = true;
  return true;
}

bool decode_and_log_sib19_if_present(const uint8_t* pdu_bytes, uint32_t pdu_len, srslog::basic_logger& logger)
{
  if (!pdu_bytes || pdu_len == 0) {
    return false;
  }

  sib19_decoded_data_t data;
  cbit_ref bref(pdu_bytes, pdu_len);

  // Check BCCH-DL-SCH container:
  // bit 0: c1 (0)
  // bit 1: sys_info (0)
  // bit 2: crit_exts: sys_info (0)
  bool c1_choice = true;
  bool sys_info_choice = true;
  bool crit_exts_choice = true;
  if (bref.unpack(c1_choice, 1) != SRSASN_SUCCESS ||
      bref.unpack(sys_info_choice, 1) != SRSASN_SUCCESS ||
      bref.unpack(crit_exts_choice, 1) != SRSASN_SUCCESS) {
    return false;
  }

  bool is_sys_info_container = (c1_choice == 0 && sys_info_choice == 0 && crit_exts_choice == 0);
  bool found_sib19 = false;

  if (is_sys_info_container) {
    bool late_ext = false;
    bool non_crit_ext = false;
    bref.unpack(late_ext, 1);
    bref.unpack(non_crit_ext, 1);
    if (late_ext) {
      varlength_field_unpack_guard late_scope(bref, false);
    }

    uint32_t nof_sibs = 0;
    unpack_integer(nof_sibs, bref, 0u, 31u);
    nof_sibs += 1;

    for (uint32_t s = 0; s < nof_sibs; ++s) {
      ValOrError enum_res = unpack_enum(25, 17, true, bref);
      if (enum_res.code != SRSASN_SUCCESS) {
        continue;
      }
      // sib19_v1700 is choice 17 in extensible choices (8 root + 9 ext)
      if (enum_res.val == 17) {
        data.received = true;
        varlength_field_unpack_guard varlen_scope(bref, false);
        found_sib19 = decode_sib19_payload_from_bref(bref, data);
        break;
      } else if (enum_res.val >= 8) {
        // Skip other extension SIB
        varlength_field_unpack_guard varlen_scope(bref, false);
      }
    }
  }

  // Fallback: check if the buffer is a direct SIB19 payload
  if (!found_sib19) {
    cbit_ref direct_bref(pdu_bytes, pdu_len);
    // Attempt direct decode
    sib19_decoded_data_t direct_data;
    if (decode_sib19_payload_from_bref(direct_bref, direct_data) && direct_data.ntn_config.present) {
      data = direct_data;
      data.received = true;
      found_sib19 = true;
    }
  }

  if (!data.received) {
    return false;
  }

  // Output structured logs matching exact required format
  logger.info("[SIB19] Received SIB19");

  if (!data.decoded_successfully) {
    logger.warning("[SIB19] Failed to decode SIB19 content");
    return true;
  }

  logger.info("[SIB19] Decoded successfully");

  if (data.ntn_config.present) {
    logger.info("[SIB19] ntn-Config-r17 present");

    if (data.ntn_config.cell_specific_koffset_present) {
      logger.info("[SIB19] cellSpecificKoffset-r17 = %u", (unsigned)data.ntn_config.cell_specific_koffset);
    } else {
      logger.debug("[SIB19] cellSpecificKoffset-r17 not present");
    }

    if (data.ntn_config.ntn_ul_sync_validity_dur_present) {
      logger.info("[SIB19] ntn-UlSyncValidityDuration-r17 = %s", data.ntn_config.ntn_ul_sync_validity_dur.c_str());
    } else {
      logger.debug("[SIB19] ntn-UlSyncValidityDuration-r17 not present");
    }

    if (data.ntn_config.ta_info.present) {
      logger.info("[SIB19] ta-Info-r17 present");
      logger.info("[SIB19] ta-Common-r17 = %u", (unsigned)data.ntn_config.ta_info.ta_common);
      if (data.ntn_config.ta_info.ta_common_drift_present) {
        logger.info("[SIB19] ta-CommonDrift-r17 = %d", (int)data.ntn_config.ta_info.ta_common_drift);
      } else {
        logger.debug("[SIB19] ta-CommonDrift-r17 not present");
      }
      if (data.ntn_config.ta_info.ta_common_drift_variant_present) {
        logger.info("[SIB19] ta-CommonDriftVariant-r17 = %u", (unsigned)data.ntn_config.ta_info.ta_common_drift_variant);
      } else {
        logger.debug("[SIB19] ta-CommonDriftVariant-r17 not present");
      }
    } else {
      logger.debug("[SIB19] ta-Info-r17 not present");
    }

    if (data.ntn_config.ephemeris_info.present) {
      if (data.ntn_config.ephemeris_info.is_ecef) {
        logger.info("[SIB19] ephemeris_info_ecef present");
        logger.info("[SIB19] pos_x = %d", (int)data.ntn_config.ephemeris_info.pos_x);
        logger.info("[SIB19] pos_y = %d", (int)data.ntn_config.ephemeris_info.pos_y);
        logger.info("[SIB19] pos_z = %d", (int)data.ntn_config.ephemeris_info.pos_z);
        logger.info("[SIB19] vel_x = %d", (int)data.ntn_config.ephemeris_info.vel_x);
        logger.info("[SIB19] vel_y = %d", (int)data.ntn_config.ephemeris_info.vel_y);
        logger.info("[SIB19] vel_z = %d", (int)data.ntn_config.ephemeris_info.vel_z);
      } else if (data.ntn_config.ephemeris_info.is_orbital) {
        logger.info("[SIB19] ephemeris_orbital present");
        logger.info("[SIB19] semi_major_axis = %lu", (unsigned long)data.ntn_config.ephemeris_info.semi_major_axis);
        logger.info("[SIB19] eccentricity = %u", (unsigned)data.ntn_config.ephemeris_info.eccentricity);
        logger.info("[SIB19] periapsis = %u", (unsigned)data.ntn_config.ephemeris_info.periapsis);
        logger.info("[SIB19] longitude = %u", (unsigned)data.ntn_config.ephemeris_info.longitude);
        logger.info("[SIB19] inclination = %d", (int)data.ntn_config.ephemeris_info.inclination);
        logger.info("[SIB19] mean_anomaly = %u", (unsigned)data.ntn_config.ephemeris_info.mean_anomaly);
      }
    } else {
      logger.debug("[SIB19] ephemeris_info not present");
    }
  } else {
    logger.debug("[SIB19] ntn-Config-r17 not present in SIB19");
  }

  logger.info("[SIB19] Logging only; no NTN behavior applied");
  return true;
}

} // namespace srsue
