#include "filepicker.h"

#include "qtfilepicker.h"

#ifdef MAQ_HAS_PORTAL_FILE_PICKER
#include "portalfilepicker.h"
#endif

FilePicker *createDefaultFilePicker(QObject *parent) {
#ifdef MAQ_HAS_PORTAL_FILE_PICKER
    return new PortalFilePicker(parent);
#else
    return new QtFilePicker(parent);
#endif
}
