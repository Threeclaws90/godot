/**************************************************************************/
/*  sort_group_3d.cpp                                                     */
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

#include "sort_group_3d.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "scene/3d/visual_instance_3d.h"
#include "servers/rendering/rendering_server.h"

void SortGroup3D::_update_transform() {
	RS::get_singleton()->sort_group_set_transform(sort_group, get_global_transform());
}

void SortGroup3D::_queue_update_orders() {
	if (orders_dirty || !is_inside_tree()) {
		return;
	}
	orders_dirty = true;
	callable_mp(this, &SortGroup3D::_update_orders).call_deferred();
}

void SortGroup3D::_update_orders() {
	orders_dirty = false;
	if (!is_inside_tree()) {
		return;
	}

	if (sort_mode == SORT_MODE_NODE_ORDER) {
		LocalVector<GeometryInstance3D *> sorted;
		sorted.reserve(members.size());
		for (GeometryInstance3D *member : members) {
			sorted.push_back(member);
		}
		sorted.sort_custom<Node::Comparator>();

		for (uint32_t i = 0; i < sorted.size(); i++) {
			RS::get_singleton()->instance_set_sort_group(sorted[i]->get_instance(), sort_group, float(i));
		}
	} else {
		// The server orders the members by their sorting offset, including offsets set directly with
		// RenderingServer.instance_set_pivot_data(), so no order needs to be sent.
		for (GeometryInstance3D *member : members) {
			RS::get_singleton()->instance_set_sort_group(member->get_instance(), sort_group, 0.0);
		}
	}
}

void SortGroup3D::_watch_member_path(GeometryInstance3D *p_member, bool p_watch) {
	// The group's own child order changes arrive as NOTIFICATION_CHILD_ORDER_CHANGED, so it is not watched.
	for (Node *node = p_member->get_parent(); node && node != this; node = node->get_parent()) {
		if (p_watch) {
			uint32_t &count = watched_nodes[node];
			if (count++ == 0) {
				node->connect(SNAME("child_order_changed"), callable_mp(this, &SortGroup3D::_descendant_child_order_changed));
			}
		} else {
			HashMap<Node *, uint32_t>::Iterator E = watched_nodes.find(node);
			ERR_CONTINUE(!E);
			if (--E->value == 0) {
				node->disconnect(SNAME("child_order_changed"), callable_mp(this, &SortGroup3D::_descendant_child_order_changed));
				watched_nodes.remove(E);
			}
		}
	}
}

void SortGroup3D::_descendant_child_order_changed() {
	if (sort_mode == SORT_MODE_NODE_ORDER) {
		_queue_update_orders();
	}
}

void SortGroup3D::_register_member(GeometryInstance3D *p_member) {
	members.insert(p_member);
	_watch_member_path(p_member, true);
	_queue_update_orders();
}

void SortGroup3D::_unregister_member(GeometryInstance3D *p_member) {
	members.erase(p_member);
	_watch_member_path(p_member, false);
	RS::get_singleton()->instance_set_sort_group(p_member->get_instance(), RID(), 0.0);
	// Remaining members may need new node order indices.
	if (sort_mode == SORT_MODE_NODE_ORDER) {
		_queue_update_orders();
	}
}

void SortGroup3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_TRANSFORM_CHANGED: {
			_update_transform();
		} break;
		case NOTIFICATION_CHILD_ORDER_CHANGED: {
			if (sort_mode == SORT_MODE_NODE_ORDER) {
				_queue_update_orders();
			}
		} break;
	}
}

void SortGroup3D::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == "render_priority" && priority_overrides_group) {
		p_property.usage = PROPERTY_USAGE_NO_EDITOR;
	}
}

void SortGroup3D::set_sort_mode(SortMode p_mode) {
	if (sort_mode == p_mode) {
		return;
	}
	sort_mode = p_mode;
	RS::get_singleton()->sort_group_set_use_sorting_offset(sort_group, sort_mode == SORT_MODE_SORT_OFFSET);
	_queue_update_orders();
}

SortGroup3D::SortMode SortGroup3D::get_sort_mode() const {
	return sort_mode;
}

void SortGroup3D::set_render_priority(int p_priority) {
	render_priority = CLAMP(p_priority, RSE::MATERIAL_RENDER_PRIORITY_MIN, RSE::MATERIAL_RENDER_PRIORITY_MAX);
	RS::get_singleton()->sort_group_set_render_priority(sort_group, render_priority);
}

int SortGroup3D::get_render_priority() const {
	return render_priority;
}

void SortGroup3D::set_priority_overrides_group(bool p_enable) {
	if (priority_overrides_group == p_enable) {
		return;
	}
	priority_overrides_group = p_enable;
	RS::get_singleton()->sort_group_set_priority_overrides_group(sort_group, priority_overrides_group);
	notify_property_list_changed();
}

bool SortGroup3D::is_priority_overriding_group() const {
	return priority_overrides_group;
}

void SortGroup3D::set_force_sort_opaque(bool p_enable) {
	if (force_sort_opaque == p_enable) {
		return;
	}
	force_sort_opaque = p_enable;
	for (GeometryInstance3D *member : members) {
		member->_update_sort_group_state();
	}
}

bool SortGroup3D::is_forcing_sort_opaque() const {
	return force_sort_opaque;
}

PackedStringArray SortGroup3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (OS::get_singleton()->get_current_rendering_method() != "forward_plus") {
		warnings.push_back(RTR("SortGroup3D is only supported when using the Forward+ renderer."));
	}

	return warnings;
}

void SortGroup3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_sort_mode", "mode"), &SortGroup3D::set_sort_mode);
	ClassDB::bind_method(D_METHOD("get_sort_mode"), &SortGroup3D::get_sort_mode);

	ClassDB::bind_method(D_METHOD("set_render_priority", "priority"), &SortGroup3D::set_render_priority);
	ClassDB::bind_method(D_METHOD("get_render_priority"), &SortGroup3D::get_render_priority);

	ClassDB::bind_method(D_METHOD("set_priority_overrides_group", "enable"), &SortGroup3D::set_priority_overrides_group);
	ClassDB::bind_method(D_METHOD("is_priority_overriding_group"), &SortGroup3D::is_priority_overriding_group);

	ClassDB::bind_method(D_METHOD("set_force_sort_opaque", "enable"), &SortGroup3D::set_force_sort_opaque);
	ClassDB::bind_method(D_METHOD("is_forcing_sort_opaque"), &SortGroup3D::is_forcing_sort_opaque);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "sort_mode", PROPERTY_HINT_ENUM, "Sort Offset,Node Order"), "set_sort_mode", "get_sort_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "render_priority", PROPERTY_HINT_RANGE, itos(RSE::MATERIAL_RENDER_PRIORITY_MIN) + "," + itos(RSE::MATERIAL_RENDER_PRIORITY_MAX) + ",1"), "set_render_priority", "get_render_priority");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "priority_overrides_group"), "set_priority_overrides_group", "is_priority_overriding_group");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "force_sort_opaque"), "set_force_sort_opaque", "is_forcing_sort_opaque");

	BIND_ENUM_CONSTANT(SORT_MODE_SORT_OFFSET);
	BIND_ENUM_CONSTANT(SORT_MODE_NODE_ORDER);
}

SortGroup3D::SortGroup3D() {
	sort_group = RS::get_singleton()->sort_group_create();
	RS::get_singleton()->sort_group_set_use_sorting_offset(sort_group, sort_mode == SORT_MODE_SORT_OFFSET);
	set_notify_transform(true);
}

SortGroup3D::~SortGroup3D() {
	ERR_FAIL_NULL(RenderingServer::get_singleton());
	RS::get_singleton()->free_rid(sort_group);
}
