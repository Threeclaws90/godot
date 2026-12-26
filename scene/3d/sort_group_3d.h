/**************************************************************************/
/*  sort_group_3d.h                                                       */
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

#pragma once

#include "scene/3d/node_3d.h"

class GeometryInstance3D;

class SortGroup3D : public Node3D {
	GDCLASS(SortGroup3D, Node3D);

public:
	enum SortMode {
		SORT_MODE_SORT_OFFSET,
		SORT_MODE_NODE_ORDER,
	};

private:
	RID sort_group;

	SortMode sort_mode = SORT_MODE_SORT_OFFSET;
	int render_priority = 0;
	bool priority_overrides_group = false;
	bool force_sort_opaque = true;

	HashSet<GeometryInstance3D *> members;
	bool orders_dirty = false;

	// Nodes between this group and its members, with the number of members below each.
	// Their child order changes affect the node order of the members.
	HashMap<Node *, uint32_t> watched_nodes;

	void _update_transform();
	void _update_orders();
	void _watch_member_path(GeometryInstance3D *p_member, bool p_watch);
	void _descendant_child_order_changed();

protected:
	void _notification(int p_what);
	void _validate_property(PropertyInfo &p_property) const;
	static void _bind_methods();

public:
	void set_sort_mode(SortMode p_mode);
	SortMode get_sort_mode() const;

	void set_render_priority(int p_priority);
	int get_render_priority() const;

	void set_priority_overrides_group(bool p_enable);
	bool is_priority_overriding_group() const;

	void set_force_sort_opaque(bool p_enable);
	bool is_forcing_sort_opaque() const;

	// Used by GeometryInstance3D to join and leave the nearest SortGroup3D ancestor.
	void _register_member(GeometryInstance3D *p_member);
	void _unregister_member(GeometryInstance3D *p_member);
	void _queue_update_orders();

	PackedStringArray get_configuration_warnings() const override;

	SortGroup3D();
	~SortGroup3D();
};

VARIANT_ENUM_CAST(SortGroup3D::SortMode);
