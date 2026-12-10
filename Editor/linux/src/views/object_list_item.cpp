#include "views/object_list_item.h"

namespace end_editor::client {

    ObjectListItem::ObjectListItem(const ObjectRow& objectRow) :
        Glib::ObjectBase(typeid(ObjectListItem)), objectRow(objectRow) {}

    Glib::RefPtr<ObjectListItem> ObjectListItem::create(const ObjectRow& objectRow) {
        // GTK's list models hold GObjects: the wrapper is made the way glibmm makes its own.
        return Glib::make_refptr_for_instance<ObjectListItem>(new ObjectListItem(objectRow));
    }
}
