"""Finder layout for dmgbuild 2.0.0. Inputs are local build artifacts only."""

files = [defines["application"]]
symlinks = {"Applications": "/Applications"}
background = defines["image"]
icon = defines["icon"]
icon_locations = {"Shadow.app": (170, 280), "Applications": (510, 280)}
window_rect = ((200, 150), (680, 432))
icon_size = 112
text_size = 14
default_view = "icon-view"
format = "UDZO"
filesystem = "HFS+"
show_toolbar = False
show_status_bar = False
show_sidebar = False
show_pathbar = False
show_tab_view = False
include_icon_view_settings = True
include_list_view_settings = False
arrange_by = None
show_item_info = False
