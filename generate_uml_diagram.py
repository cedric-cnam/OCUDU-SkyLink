#!/usr/bin/env python3
"""
Publication-Grade Standardized UML 2.0 Class Diagram Generator
Includes both srsUE and oCUDU CU-UP implementation architectures
for Space-Terrestrial Multi-Connectivity (MR-DC).
"""

import os
import math
import shutil
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.patches as patches
from matplotlib.patches import Polygon

# Canvas width 8.5 x 11.8 inches calibrated for single-column rendering
fig, ax = plt.subplots(figsize=(8.5, 11.8), dpi=300)
ax.set_xlim(0, 17.0)
ax.set_ylim(0, 22.8)
ax.axis('off')

# Publication-grade color palette
c_ue_border   = '#1b4f72'  # Deep Slate Blue
c_ue_hdr      = '#eaf2f8'  # Soft Ice Blue
c_bridge_bdr  = '#145a32'  # Forest Green
c_bridge_hdr  = '#eafaf1'  # Soft Mint
c_ran_border  = '#78281f'  # Dark Crimson
c_ran_hdr     = '#fdf2e9'  # Warm Apricot
c_coord_bdr   = '#6c3483'  # Deep Purple
c_coord_hdr   = '#f4ecf7'  # Soft Lavender
c_if_border   = '#2c3e50'  # Charcoal
c_if_hdr      = '#f4f6f7'  # Cool Gray
box_bg        = '#ffffff'
c_text        = '#111111'
c_subtext     = '#444444'

# Proportional typography calibrated for IEEE column width
font_sec   = {'fontsize': 13.5, 'fontweight': 'bold', 'family': 'sans-serif'}
font_class = {'fontsize': 12.0, 'fontweight': 'bold', 'family': 'sans-serif'}
font_ste   = {'fontsize': 10.5, 'fontstyle': 'italic', 'family': 'sans-serif'}
font_body  = {'fontsize': 10.2, 'family': 'sans-serif'}
font_tag   = {'fontsize': 9.8,  'fontweight': 'bold', 'family': 'sans-serif'}
font_mult  = {'fontsize': 9.8,  'fontweight': 'bold', 'family': 'sans-serif'}

# 1. Subsystem Framing Bands
rect_ue = patches.FancyBboxPatch((0.25, 11.55), 16.5, 10.9, boxstyle="round,pad=0.10",
                                 edgecolor='#90caf9', facecolor='#fbfdff', linewidth=1.2, linestyle=':')
ax.add_patch(rect_ue)
ax.text(0.55, 22.05, "UE Subsystem (srsUE Monolithic Cross-Stack Linking)", **font_sec, color='#154360')

rect_ran = patches.FancyBboxPatch((0.25, 0.35), 16.5, 10.85, boxstyle="round,pad=0.10",
                                  edgecolor='#ffcc80', facecolor='#fffdfc', linewidth=1.2, linestyle=':')
ax.add_patch(rect_ran)
ax.text(0.55, 10.80, "RAN Subsystem (oCUDU CU-UP Disaggregated F1-U Anchoring)", **font_sec, color='#78281f')

# 2. Precision Class Box Renderer
def draw_class_box(ax, x, top_y, w, class_name, stereotype=None, attributes=None, methods=None, 
                   header_bg='#ffffff', border_col='#000000'):
    line_h = 0.46
    hdr_h = 0.92 if stereotype else 0.68
    
    attr_count = len(attributes) if attributes else 0
    meth_count = len(methods) if methods else 0
    
    attr_h = (attr_count * line_h + 0.18) if attr_count > 0 else 0.25
    meth_h = (meth_count * line_h + 0.18) if meth_count > 0 else 0.25
    
    total_h = hdr_h + attr_h + meth_h
    bot_y = top_y - total_h
    
    # Outer rectangle
    outer = patches.Rectangle((x, bot_y), w, total_h, edgecolor=border_col, facecolor=box_bg, linewidth=1.2, zorder=2)
    ax.add_patch(outer)
    
    # Header compartment
    hdr_y = top_y - hdr_h
    hdr_rect = patches.Rectangle((x, hdr_y), w, hdr_h, edgecolor=border_col, facecolor=header_bg, linewidth=1.2, zorder=3)
    ax.add_patch(hdr_rect)
    
    if stereotype:
        ax.text(x + w/2, top_y - 0.26, stereotype, ha='center', va='center', **font_ste, color=c_subtext, zorder=4)
        ax.text(x + w/2, top_y - 0.58, class_name, ha='center', va='center', **font_class, color=border_col, zorder=4)
    else:
        ax.text(x + w/2, top_y - (hdr_h/2), class_name, ha='center', va='center', **font_class, color=border_col, zorder=4)
        
    ax.plot([x, x + w], [hdr_y, hdr_y], color=border_col, lw=1.2, zorder=4)
    
    # Attributes compartment
    div_attr_y = hdr_y - attr_h
    if attributes:
        cur_y = hdr_y - 0.26
        for attr in attributes:
            ax.text(x + 0.20, cur_y, attr, ha='left', va='center', **font_body, color=c_text, zorder=4)
            cur_y -= line_h
    ax.plot([x, x + w], [div_attr_y, div_attr_y], color=border_col, lw=1.0, zorder=4)
    
    # Methods compartment
    if methods:
        cur_y = div_attr_y - 0.26
        for m in methods:
            ax.text(x + 0.20, cur_y, m, ha='left', va='center', **font_body, color=c_text, zorder=4)
            cur_y -= line_h
            
    anchors = {
        'top': (x + w/2, top_y),
        'bottom': (x + w/2, bot_y),
        'left': (x, (top_y + bot_y)/2),
        'right': (x + w, (top_y + bot_y)/2),
        'mid_x': x + w/2,
        'mid_y': (top_y + bot_y)/2,
        'top_y': top_y,
        'bot_y': bot_y,
        'left_x': x,
        'right_x': x + w,
        'w': w,
        'h': total_h
    }
    return anchors

# UML 2.0 Realization
def draw_realization(ax, p_start, p_end):
    sx, sy = p_start
    ex, ey = p_end
    dx, dy = ex - sx, ey - sy
    dist = math.hypot(dx, dy)
    ux, uy = dx/dist, dy/dist
    head_len = 0.32
    head_w = 0.20
    
    base_x = ex - ux * head_len
    base_y = ey - uy * head_len
    perp_x = -uy * head_w
    perp_y = ux * head_w
    
    ax.plot([sx, base_x], [sy, base_y], color='#111111', lw=1.2, linestyle='--', zorder=5)
    tri = Polygon([[ex, ey], [base_x + perp_x, base_y + perp_y], [base_x - perp_x, base_y - perp_y]],
                  closed=True, edgecolor='#111111', facecolor='#ffffff', lw=1.2, zorder=6)
    ax.add_patch(tri)

# UML 2.0 Composition
def draw_composition(ax, p_start, p_end, label=None):
    sx, sy = p_start
    ex, ey = p_end
    dx, dy = ex - sx, ey - sy
    dist = math.hypot(dx, dy)
    ux, uy = dx/dist, dy/dist
    d_len = 0.32
    d_w = 0.16
    
    tip_x = sx + ux * d_len
    tip_y = sy + uy * d_len
    perp_x = -uy * d_w
    perp_y = ux * d_w
    
    diamond = Polygon([[sx, sy],
                       [sx + ux*(d_len/2) + perp_x, sy + uy*(d_len/2) + perp_y],
                       [tip_x, tip_y],
                       [sx + ux*(d_len/2) - perp_x, sy + uy*(d_len/2) - perp_y]],
                      closed=True, edgecolor='#111111', facecolor='#111111', lw=1.2, zorder=6)
    ax.add_patch(diamond)
    ax.plot([tip_x, ex], [tip_y, ey], color='#111111', lw=1.2, zorder=5)
    if label:
        ax.text((sx+ex)/2 - 0.22, (sy+ey)/2, label, **font_tag, color='#154360', ha='right', va='center', zorder=7)

# UML 2.0 Directed Association
def draw_association(ax, p_start, p_end, zorder=5, color='#111111', linestyle='-'):
    arrow = patches.FancyArrowPatch(p_start, p_end, arrowstyle="-|>", mutation_scale=12,
                                    color=color, lw=1.2, linestyle=linestyle, zorder=zorder)
    ax.add_patch(arrow)

# Geometry constants (central gap = 3.40 data units)
box_w = 6.25
x_left = 0.55
x_right = 10.20

# ==============================================================================
# SECTION A: UE SUBSYSTEM (srsUE)
# ==============================================================================

# Class 1: srsran::pdcp (Top Left)
a_pdcp = draw_class_box(ax, x=x_left, top_y=21.45, w=box_w,
                        class_name="srsran::pdcp",
                        stereotype="<<Master Node Layer 2>>",
                        attributes=["- split_bridge : rlc_split_bridge",
                                    "- rlc_sn : rlc_interface_pdcp*"],
                        methods=["+ init(config) : void",
                                 "+ write_sdu(lcid, sdu) : void",
                                 "+ set_rlc_sn(rlc*) : void"],
                        header_bg=c_ue_hdr, border_col=c_ue_border)

# Interface: rlc_interface_pdcp (Top Right)
a_if = draw_class_box(ax, x=x_right, top_y=21.45, w=box_w,
                      class_name="rlc_interface_pdcp",
                      stereotype="<<interface>>",
                      attributes=None,
                      methods=["+ write_sdu(lcid, sdu) = 0",
                               "+ discard_sdu(lcid, sn) = 0",
                               "+ sdu_queue_is_full(lcid) = 0"],
                      header_bg=c_if_hdr, border_col=c_if_border)

# Class 2: rlc_split_bridge (Bottom Left)
a_bridge = draw_class_box(ax, x=x_left, top_y=17.00, w=box_w,
                          class_name="rlc_split_bridge",
                          stereotype="<<bridge, multiplexer>>",
                          attributes=["- ratio_mn, ratio_sn : uint32_t",
                                      "- duplication_mode : bool",
                                      "+ mn_rlc : rlc_interface_pdcp*",
                                      "+ sn_rlc : rlc_interface_pdcp*"],
                          methods=["+ write_sdu(lcid, sdu) : void",
                                   "+ check_runtime_ratio() : void",
                                   "+ apply_ratio_str(str) : void",
                                   "+ sdu_queue_is_full(lcid) : bool"],
                          header_bg=c_bridge_hdr, border_col=c_bridge_bdr)

# Class 3: srsran::rlc (Bottom Right)
a_rlc = draw_class_box(ax, x=x_right, top_y=17.50, w=box_w,
                       class_name="srsran::rlc",
                       stereotype="<<RLC Leg (TN / NTN)>>",
                       attributes=["- tx_sdu_queue : buffer_t",
                                   "- rb_is_um : bool",
                                   "+ lcid : uint32_t"],
                       methods=["+ write_sdu(lcid, sdu) : void",
                                "+ set_pdcp(pdcp*) : void",
                                "+ sdu_queue_is_full(lcid) : bool",
                                "+ discard_sdu(lcid, sn) : void"],
                       header_bg=c_ue_hdr, border_col=c_ue_border)

# UE Relationships:
# 1. Composition: pdcp embeds rlc_split_bridge
draw_composition(ax, a_pdcp['bottom'], a_bridge['top'])
ax.text(a_pdcp['mid_x'] - 0.25, (a_pdcp['bot_y'] + a_bridge['top_y'])/2, "embeds", **font_tag, color='#154360', ha='right', va='center')
ax.text(a_pdcp['mid_x'] + 0.22, a_pdcp['bot_y'] - 0.12, "1", **font_mult, color='#333333', ha='left', va='top')
ax.text(a_bridge['mid_x'] + 0.22, a_bridge['top_y'] + 0.12, "1", **font_mult, color='#333333', ha='left', va='bottom')

# 2. Realization: srsran::rlc implements rlc_interface_pdcp
draw_realization(ax, a_rlc['top'], a_if['bottom'])

# 3. Association: Uplink SDU dispatch from Bridge to RLC entities
y_ul = 13.95
draw_association(ax, (a_bridge['right_x'], y_ul), (a_rlc['left_x'], y_ul), zorder=5)
ax.text(8.50, 14.38, "+mn_rlc / +sn_rlc\n(UL dispatch)", **font_tag, color='#154360', ha='center', va='bottom',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#aed6f1', lw=0.7), zorder=7)
ax.text(a_bridge['right_x'] + 0.18, y_ul - 0.16, "1", **font_mult, color='#444444', ha='left', va='top')
ax.text(a_rlc['left_x'] - 0.18, y_ul - 0.16, "1..2", **font_mult, color='#444444', ha='right', va='top')

# 4. Realization: rlc_split_bridge implements rlc_interface_pdcp (Stepped path)
x_step1 = 7.70
ax.plot([a_bridge['right_x'], x_step1], [16.0, 16.0], color='#111111', lw=1.2, linestyle='--', zorder=5)
ax.plot([x_step1, x_step1], [16.0, 20.3], color='#111111', lw=1.2, linestyle='--', zorder=5)
draw_realization(ax, (x_step1, 20.3), (a_if['left_x'], 20.3))

# 5. Association: Downlink SDU return delivery from RLC to Master PDCP
y_dl = 18.2
x_step2 = 9.30
ax.plot([a_rlc['left_x'], x_step2], [16.6, 16.6], color='#111111', lw=1.2, zorder=8)
ax.plot([x_step2, x_step2], [16.6, y_dl], color='#111111', lw=1.2, zorder=8)
ax.plot([x_step1 - 0.15, x_step1 + 0.15], [y_dl, y_dl], color='#ffffff', lw=4.5, zorder=7)
draw_association(ax, (x_step2, y_dl), (a_pdcp['right_x'], y_dl), zorder=8)
ax.text(8.50, y_dl + 0.35, "+pdcp_mn (DL)", **font_tag, color='#154360', ha='center', va='bottom',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#aed6f1', lw=0.6), zorder=9)


# ==============================================================================
# SECTION B: RAN SUBSYSTEM (oCUDU CU-UP)
# ==============================================================================

# Class 4: drb_context (CU-UP Anchor, Top Left)
a_cu = draw_class_box(ax, x=x_left, top_y=10.35, w=box_w,
                      class_name="ocuup::drb_context",
                      stereotype="<<CU-UP DRB Context Anchor>>",
                      attributes=["- drb_id : drb_id_t",
                                  "- f1u_ul_teid, sn_teid : gtpu_teid_t",
                                  "- pdcp : unique_ptr<pdcp_entity>",
                                  "+ pdcp_adapter : pdcp_f1u_adapter"],
                      methods=["+ stop() : void"],
                      header_bg=c_ran_hdr, border_col=c_ran_border)

# Class 5: mrdc_cu_bridge (Cross-Link Coordinator, Top Right)
a_coord = draw_class_box(ax, x=x_right, top_y=10.35, w=box_w,
                         class_name="ocuup::mrdc_cu_bridge",
                         stereotype="<<static coordinator>>",
                         attributes=["- mn_adapter : pdcp_f1u_adapter*",
                                     "- mn_handler : f1u_handler*",
                                     "- sn_handler : f1u_handler*"],
                         methods=["+ register_mn(adapter, h) : void",
                                  "+ register_sn(handler) : void",
                                  "+ unregister_mn / sn() : void"],
                         header_bg=c_coord_hdr, border_col=c_coord_bdr)

# Class 6: pdcp_f1u_adapter (CU-UP Split Bridge, Bottom Left)
a_adapt = draw_class_box(ax, x=x_left, top_y=5.65, w=box_w,
                         class_name="ocuup::pdcp_f1u_adapter",
                         stereotype="<<bridge, multiplexer>>",
                         attributes=["- f1u_handler_mn : f1u_handler*",
                                     "- f1u_handler_sn : f1u_handler*",
                                     "- ratio_mn, ratio_sn : uint32_t",
                                     "- duplication_mode : bool"],
                         methods=["+ on_new_pdu(pdu, is_retx) : void",
                                  "+ connect_f1u_sn(handler*) : void",
                                  "+ check_runtime_ratio() : void",
                                  "+ apply_ratio_str(str) : void"],
                         header_bg=c_ran_hdr, border_col=c_ran_border)

# Class 7: f1u_bearer (Dual GTP-U F1-U Sockets, Bottom Right)
a_f1u = draw_class_box(ax, x=x_right, top_y=5.00, w=box_w,
                       class_name="ocuup::f1u_bearer",
                       stereotype="<<Dual GTP-U F1-U Sockets>>",
                       attributes=["- du_ip : 127.0.10.2 / 127.0.10.3",
                                   "- teid : gtpu_teid_t",
                                   "- target_du : DU_1 (TN) | DU_2 (NTN)"],
                       methods=["+ handle_sdu(pdu, is_retx) : void",
                                "+ discard_sdu(pdcp_sn) : void",
                                "+ stop() : void"],
                       header_bg=c_ran_hdr, border_col=c_ran_border)

# RAN Relationships:
# 1. Composition: drb_context embeds pdcp_f1u_adapter (Vertical, left column)
draw_composition(ax, a_cu['bottom'], a_adapt['top'])
ax.text(a_cu['mid_x'] - 0.25, (a_cu['bot_y'] + a_adapt['top_y'])/2, "embeds", **font_tag, color='#78281f', ha='right', va='center')
ax.text(a_cu['mid_x'] + 0.22, a_cu['bot_y'] - 0.12, "1", **font_mult, color='#555555', ha='left', va='top')
ax.text(a_adapt['mid_x'] + 0.22, a_adapt['top_y'] + 0.12, "1", **font_mult, color='#555555', ha='left', va='bottom')

# 2. Association: drb_context registers UE0/UE1 with mrdc_cu_bridge (Horizontal top)
y_reg = 8.50
draw_association(ax, (a_cu['right_x'], y_reg), (a_coord['left_x'], y_reg), zorder=5)
ax.text(8.50, 8.92, "+register_mn / +sn\n(cross-link trigger)", **font_tag, color='#6c3483', ha='center', va='bottom',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#d7bde2', lw=0.7), zorder=7)
ax.text(a_cu['right_x'] + 0.18, y_reg - 0.16, "1", **font_mult, color='#555555', ha='left', va='top')
ax.text(a_coord['left_x'] - 0.18, y_reg - 0.16, "1", **font_mult, color='#555555', ha='right', va='top')

# 3. Association: mrdc_cu_bridge acquires SN handler from f1u_bearer (Vertical right, non-overlapping)
x_f1u_link = a_f1u['mid_x'] + 1.20
draw_association(ax, (x_f1u_link, a_f1u['top_y']), (x_f1u_link, a_coord['bot_y']), zorder=5, color='#6c3483')
ax.text(x_f1u_link - 0.35, (a_coord['bot_y'] + a_f1u['top_y'])/2, "+sn_handler\n(acquisition)",
        **font_tag, color='#6c3483', ha='right', va='center',
        bbox=dict(boxstyle='round,pad=0.14', facecolor='#ffffff', edgecolor='#d7bde2', lw=0.7), zorder=7)

# 4. Association: pdcp_f1u_adapter dispatches DL PDUs to Dual F1-U Sockets (Horizontal bottom through methods)
y_ran = 1.35
draw_association(ax, (a_adapt['right_x'], y_ran), (a_f1u['left_x'], y_ran), zorder=5)
ax.text(8.50, 1.78, "+f1u_handler_mn / +sn\n(DL dispatch)", **font_tag, color='#78281f', ha='center', va='bottom',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#ffcc80', lw=0.7), zorder=7)
ax.text(a_adapt['right_x'] + 0.18, y_ran - 0.16, "1", **font_mult, color='#555555', ha='left', va='top')
ax.text(a_f1u['left_x'] - 0.18, y_ran - 0.16, "1..2", **font_mult, color='#555555', ha='right', va='top')

# 5. Stepped dashed coordination line: mrdc_cu_bridge connects SN handler into adapter
x_step_cu = 8.35
y_step_top = 7.10
y_step_bot = 3.40
ax.plot([a_coord['left_x'], x_step_cu], [y_step_top, y_step_top], color='#6c3483', lw=1.2, linestyle=':', zorder=5)
ax.plot([x_step_cu, x_step_cu], [y_step_top, y_step_bot], color='#6c3483', lw=1.2, linestyle=':', zorder=5)
draw_association(ax, (x_step_cu, y_step_bot), (a_adapt['right_x'], y_step_bot), zorder=6, color='#6c3483', linestyle=':')
ax.text(7.55, y_step_bot + 0.32, "connect_f1u_sn()", **font_tag, color='#6c3483', ha='center', va='bottom',
        bbox=dict(boxstyle='round,pad=0.14', facecolor='#ffffff', edgecolor='#d7bde2', lw=0.6), zorder=7)


# Target save directories
PRIMARY_DIR = "/root/internship-repo/Adaptive Cross-Layer Recovery for PDCP Split Bearers in space-terrestrial Multi-Connectivity/Sections/Architectural Description/Images"
EXTRA_DIRS = [
    "/root/internship-repo/project/Sections/Architectural Description/Images",
    "/root/internship-repo/project/figures"
]

os.makedirs(PRIMARY_DIR, exist_ok=True)
png_path = os.path.join(PRIMARY_DIR, "uml_class_diagram.png")
jpg_path = os.path.join(PRIMARY_DIR, "uml_class_diagram.jpg")

plt.tight_layout(pad=0.08)
plt.savefig(png_path, dpi=300, bbox_inches='tight')
plt.savefig(jpg_path, dpi=300, bbox_inches='tight')
plt.close(fig)

for extra_dir in EXTRA_DIRS:
    os.makedirs(extra_dir, exist_ok=True)
    shutil.copyfile(png_path, os.path.join(extra_dir, "uml_class_diagram.png"))
    shutil.copyfile(jpg_path, os.path.join(extra_dir, "uml_class_diagram.jpg"))

print("[+] Standardized UML 2.0 class diagram with both srsUE and oCUDU CU-UP implementation generated successfully!")
