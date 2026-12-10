#pragma once

#include "storage.h"

#include <glibmm/object.h>
#include <glibmm/refptr.h>

namespace end_editor::client {

    // An object template as a row of the Objects mode's table (a GObject: what GTK's list models hold).
    class ObjectListItem : public Glib::Object {
      public:
        ObjectRow objectRow;

        static Glib::RefPtr<ObjectListItem> create(const ObjectRow& objectRow);

      protected:
        explicit ObjectListItem(const ObjectRow& objectRow);
    };
}
