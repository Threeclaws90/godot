/**************************************************************************/
/*  texture_rect.cpp                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "texture_rect.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/resources/atlas_texture.h"
#include "servers/rendering/rendering_server.h"

void TextureRect::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_DRAW: {
			if (texture.is_null()) {
				return;
			}

			Rect2 texture_rect = get_actual_texture_rect();
			Rect2 region;
			bool tile = stretch_mode == STRETCH_TILE;		

			texture_rect.size.width *= hflip ? -1.0f : 1.0f;
			texture_rect.size.height *= vflip ? -1.0f : 1.0f;

			if (stretch_mode == STRETCH_KEEP_ASPECT_COVERED) {
				Vector2 size = get_size();

				Size2 tex_size = texture->get_size();
				Size2 scale_size(size.width / tex_size.width, size.height / tex_size.height);
				float scale = scale_size.width > scale_size.height ? scale_size.width : scale_size.height;
				Size2 scaled_tex_size = tex_size * scale;

				region.position = ((scaled_tex_size - size) / scale).abs() / 2.0f;
				region.size = size / scale;
			}

			if (region.has_area()) {
				draw_texture_rect_region(texture, texture_rect, region);
			} else {
				// `draw_texture_rect` doesn't support tiling an AtlasTexture.
				// Workaround using nine patch. Doesn't work properly for non-zero margin, nesting AtlasTextures is fine otherwise.
				if (tile && Object::cast_to<AtlasTexture>(*texture)) {
					Rect2 src_rect(Vector2(), texture->get_size());
					Rect2 dst_rect(texture_rect);
					Ref<AtlasTexture> at = texture;
					bool anything_to_draw = true;
					while (anything_to_draw && at.is_valid()) {
						anything_to_draw = at->get_rect_region(dst_rect, src_rect, dst_rect, src_rect);
						at = at->get_atlas();
					}
					if (anything_to_draw) {
						RS::get_singleton()->canvas_item_add_nine_patch(get_canvas_item(), dst_rect, src_rect, texture->get_scaled_rid(), Vector2(), Vector2(), RSE::NINE_PATCH_TILE, RSE::NINE_PATCH_TILE, true);
					}
				} else {
					draw_texture_rect(texture, Rect2(texture_rect), tile);
				}
			}
		} break;
		case NOTIFICATION_RESIZED: {
			update_minimum_size();
		} break;
	}
}

Size2 TextureRect::get_minimum_size() const {
	if (texture.is_valid()) {
		switch (expand_mode) {
			case EXPAND_KEEP_SIZE: {
				return texture->get_size();
			} break;
			case EXPAND_IGNORE_SIZE: {
				return Size2();
			} break;
			case EXPAND_FIT_WIDTH: {
				return Size2(get_size().y, 0);
			} break;
			case EXPAND_FIT_WIDTH_PROPORTIONAL: {
				real_t ratio = real_t(texture->get_width()) / texture->get_height();
				return Size2(get_size().y * ratio, 0);
			} break;
			case EXPAND_FIT_HEIGHT: {
				return Size2(0, get_size().x);
			} break;
			case EXPAND_FIT_HEIGHT_PROPORTIONAL: {
				real_t ratio = real_t(texture->get_height()) / texture->get_width();
				return Size2(0, get_size().x * ratio);
			} break;
		}
	}
	return Size2();
}

PackedStringArray TextureRect::get_configuration_warnings() const {
	PackedStringArray warnings = Control::get_configuration_warnings();

	if (stretch_mode == STRETCH_TILE) {
		Ref<AtlasTexture> at = texture;
		while (at.is_valid()) {
			if (at->get_margin() != Rect2()) {
				warnings.push_back(vformat(RTR("STRETCH_TILE mode is not supported for an AtlasTexture with non-zero margin.")));
				break;
			}
			at = at->get_atlas();
		}
	}

	return warnings;
}

void TextureRect::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_texture", "texture"), &TextureRect::set_texture);
	ClassDB::bind_method(D_METHOD("get_texture"), &TextureRect::get_texture);
	ClassDB::bind_method(D_METHOD("set_expand_mode", "expand_mode"), &TextureRect::set_expand_mode);
	ClassDB::bind_method(D_METHOD("get_expand_mode"), &TextureRect::get_expand_mode);
	ClassDB::bind_method(D_METHOD("set_flip_h", "enable"), &TextureRect::set_flip_h);
	ClassDB::bind_method(D_METHOD("is_flipped_h"), &TextureRect::is_flipped_h);
	ClassDB::bind_method(D_METHOD("set_flip_v", "enable"), &TextureRect::set_flip_v);
	ClassDB::bind_method(D_METHOD("is_flipped_v"), &TextureRect::is_flipped_v);
	ClassDB::bind_method(D_METHOD("set_use_actual_size_anchor_rect", "value"), &TextureRect::set_use_actual_size_anchor_rect);
	ClassDB::bind_method(D_METHOD("is_using_actual_size_anchor_rect"), &TextureRect::is_using_actual_size_anchor_rect);
	ClassDB::bind_method(D_METHOD("set_stretch_mode", "stretch_mode"), &TextureRect::set_stretch_mode);
	ClassDB::bind_method(D_METHOD("get_stretch_mode"), &TextureRect::get_stretch_mode);
	ClassDB::bind_method(D_METHOD("get_actual_texture_rect"), &TextureRect::get_actual_texture_rect);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "texture", PROPERTY_HINT_RESOURCE_TYPE, Texture2D::get_class_static()), "set_texture", "get_texture");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "expand_mode", PROPERTY_HINT_ENUM, "Keep Size,Ignore Size,Fit Width,Fit Width Proportional,Fit Height,Fit Height Proportional"), "set_expand_mode", "get_expand_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "stretch_mode", PROPERTY_HINT_ENUM, "Scale,Tile,Keep,Keep Centered,Keep Aspect,Keep Aspect Centered,Keep Aspect Covered"), "set_stretch_mode", "get_stretch_mode");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "flip_h"), "set_flip_h", "is_flipped_h");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "flip_v"), "set_flip_v", "is_flipped_v");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_actual_size_anchor"), "set_use_actual_size_anchor_rect", "is_using_actual_size_anchor_rect");

	BIND_ENUM_CONSTANT(EXPAND_KEEP_SIZE);
	BIND_ENUM_CONSTANT(EXPAND_IGNORE_SIZE);
	BIND_ENUM_CONSTANT(EXPAND_FIT_WIDTH);
	BIND_ENUM_CONSTANT(EXPAND_FIT_WIDTH_PROPORTIONAL);
	BIND_ENUM_CONSTANT(EXPAND_FIT_HEIGHT);
	BIND_ENUM_CONSTANT(EXPAND_FIT_HEIGHT_PROPORTIONAL);

	BIND_ENUM_CONSTANT(STRETCH_SCALE);
	BIND_ENUM_CONSTANT(STRETCH_TILE);
	BIND_ENUM_CONSTANT(STRETCH_KEEP);
	BIND_ENUM_CONSTANT(STRETCH_KEEP_CENTERED);
	BIND_ENUM_CONSTANT(STRETCH_KEEP_ASPECT);
	BIND_ENUM_CONSTANT(STRETCH_KEEP_ASPECT_CENTERED);
	BIND_ENUM_CONSTANT(STRETCH_KEEP_ASPECT_COVERED);
}

#ifndef DISABLE_DEPRECATED
bool TextureRect::_set(const StringName &p_name, const Variant &p_value) {
	if ((p_name == SNAME("expand") || p_name == SNAME("ignore_texture_size")) && p_value.operator bool()) {
		expand_mode = EXPAND_IGNORE_SIZE;
		return true;
	}
	return false;
}
#endif

void TextureRect::_texture_changed() {
	queue_redraw();
	update_minimum_size();
	update_configuration_warnings();
}

void TextureRect::_anchors_changed() {
	item_rect_changed(true);
	_update_child_anchors(this);
	update_minimum_size();
	queue_redraw();
}

void TextureRect::_update_child_anchors(Node* node, bool exclude_self) {
	if (!use_actual_size_anchor_rect) {
		return;
	}

	Dictionary child_offsets = Dictionary();

	_gather_child_offsets(this, child_offsets);

	Array control_nodes = child_offsets.keys();
	for (int i = 0; i < control_nodes.size(); i++) {
		Control* control = Object::cast_to<Control>(control_nodes[i]);
		if (control) {
			control->notify_thread_safe(NOTIFICATION_TRANSLATION_CHANGED);
			control->queue_redraw();
		}
	}

	/*for (int i = 0; i < control_nodes.size(); i++) {
		Control* control = Object::cast_to<Control>(control_nodes[i]);
		if (!control) {
			continue;
		}
		PackedFloat32Array layout_data = child_offsets.get(control, PackedFloat32Array());
		for (int j = 0; j < 4; j++) {
			control->set_anchor_and_offset(Side(j), layout_data[j], layout_data[j + 4], false);
		}
	}*/
}

void TextureRect::_gather_child_offsets(Node* node, Dictionary dictionary) const {
	Control* control = Object::cast_to<Control>(node);
	if (control) {
		PackedFloat32Array layout_data = PackedFloat32Array();
		layout_data.resize(8);
		for (int i = 0; i < 4; i++) {
			layout_data.set(i, control->get_anchor(Side(i)));
			layout_data.set(i + 4, control->get_offset(Side(i)));
		}
		dictionary[control] = layout_data;
	}
	for (int i = 0; i < node->get_child_count(); i++) {
		_gather_child_offsets(node->get_child(i), dictionary);
	}
}

void TextureRect::set_texture(const Ref<Texture2D> &p_tex) {
	if (p_tex == texture) {
		return;
	}

	if (texture.is_valid()) {
		texture->disconnect_changed(callable_mp(this, &TextureRect::_texture_changed));
	}

	texture = p_tex;

	if (texture.is_valid()) {
		texture->connect_changed(callable_mp(this, &TextureRect::_texture_changed));
	}

	_texture_changed();
}

Ref<Texture2D> TextureRect::get_texture() const {
	return texture;
}

void TextureRect::set_expand_mode(ExpandMode p_mode) {
	if (expand_mode == p_mode) {
		return;
	}

	expand_mode = p_mode;
	queue_redraw();
	update_minimum_size();
}

TextureRect::ExpandMode TextureRect::get_expand_mode() const {
	return expand_mode;
}

void TextureRect::set_stretch_mode(StretchMode p_mode) {
	if (stretch_mode == p_mode) {
		return;
	}

	stretch_mode = p_mode;
	_anchors_changed();
	queue_redraw();
	update_configuration_warnings();
}

TextureRect::StretchMode TextureRect::get_stretch_mode() const {
	return stretch_mode;
}

void TextureRect::set_flip_h(bool p_flip) {
	if (hflip == p_flip) {
		return;
	}
	hflip = p_flip;

	if (is_ready()) {
		real_t anchors[2] = {get_anchor(SIDE_LEFT), get_anchor(SIDE_RIGHT)};
		real_t offsets[2] = {get_offset(SIDE_LEFT), get_offset(SIDE_RIGHT)};
		set_anchor_and_offset(SIDE_LEFT, 1.0 - anchors[1], offsets[1], false);
		set_anchor_and_offset(SIDE_RIGHT, 1.0 - anchors[0], offsets[0], false);
	}
}

bool TextureRect::is_flipped_h() const {
	return hflip;
}

void TextureRect::set_flip_v(bool p_flip) {
	if (vflip == p_flip) {
		return;
	}

	vflip = p_flip;

	if (is_ready()) {
		real_t anchors[2] = {get_anchor(SIDE_TOP), get_anchor(SIDE_BOTTOM)};
		real_t offsets[2] = {get_offset(SIDE_TOP), get_offset(SIDE_BOTTOM)};
		set_anchor_and_offset(SIDE_BOTTOM, 1.0 - anchors[0], -offsets[0], true);
		set_anchor_and_offset(SIDE_TOP, 1.0 - anchors[1], -offsets[1], true);
	}
}

bool TextureRect::is_flipped_v() const {
	return vflip;
}

void TextureRect::set_use_actual_size_anchor_rect(bool p_flip) {
	use_actual_size_anchor_rect = p_flip;
	_anchors_changed();
}

bool TextureRect::is_using_actual_size_anchor_rect() const {
	return use_actual_size_anchor_rect;
}

Rect2 TextureRect::get_actual_texture_rect() const
{
	if (texture.is_null()) {
		return Rect2i();
	}

	Vector2 control_size = get_size();

	// Size
	Size2 size;

	switch (stretch_mode) {
		case STRETCH_KEEP_ASPECT_COVERED:
		case STRETCH_SCALE:
		case STRETCH_TILE: {
			size = control_size;
		} break;
		case STRETCH_KEEP:
		case STRETCH_KEEP_CENTERED: {
			size = texture->get_size();
		} break;
		case STRETCH_KEEP_ASPECT_CENTERED:
		case STRETCH_KEEP_ASPECT: {
			size = control_size;
			int tex_width = texture->get_width() * size.height / texture->get_height();
			int tex_height = size.height;

			if (tex_width > size.width) {
				tex_width = size.width;
				tex_height = texture->get_height() * tex_width / texture->get_width();
			}

			size.width = tex_width;
			size.height = tex_height;
		} break;
	}

	// Offset
	Point2 offset;

	switch (stretch_mode) {
		case STRETCH_KEEP_ASPECT_CENTERED: {
			
			int tex_width = texture->get_width() * control_size.height / texture->get_height();
			int tex_height = control_size.height;

			if (tex_width > control_size.width) {
				tex_width = control_size.width;
				tex_height = texture->get_height() * tex_width / texture->get_width();
			}

			offset.x += (control_size.width - tex_width) / 2;
			offset.y += (control_size.height - tex_height) / 2;
		} break;
		case STRETCH_KEEP_CENTERED: {
			offset = (control_size - texture->get_size()) / 2;
		} break;
	}

	return Rect2(offset, size);
}

Rect2 TextureRect::get_anchorable_rect() const {
	ERR_READ_THREAD_GUARD_V(Rect2());
	if (use_actual_size_anchor_rect) {			
		return get_actual_texture_rect();
	} else {
		return Control::get_anchorable_rect();
	}
}

TextureRect::TextureRect() {
	set_mouse_filter(MOUSE_FILTER_PASS);
}

TextureRect::~TextureRect() {
}
