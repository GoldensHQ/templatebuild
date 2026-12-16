"""QML list model for the template's tweaks."""
from __future__ import annotations

from PySide6.QtCore import QAbstractListModel, QModelIndex, Qt, Slot


class TweakListModel(QAbstractListModel):
    ROLES = {
        Qt.UserRole + 1: "id",
        Qt.UserRole + 2: "label",
        Qt.UserRole + 3: "description",
        Qt.UserRole + 4: "kind",
        Qt.UserRole + 5: "defaultOn",
        Qt.UserRole + 6: "pathSummary",
        Qt.UserRole + 7: "risk",
        Qt.UserRole + 8: "minVersion",
        Qt.UserRole + 9: "maxVersion",
        Qt.UserRole + 10: "controlSummary",
    }

    def __init__(self, parent=None):
        super().__init__(parent)
        self._rows: list[dict] = []

    def roleNames(self):
        return {role: name.encode() for role, name in self.ROLES.items()}

    def rowCount(self, parent=QModelIndex()):
        return 0 if parent.isValid() else len(self._rows)

    def data(self, index, role=Qt.DisplayRole):
        if not index.isValid() or not 0 <= index.row() < len(self._rows):
            return None
        return self._rows[index.row()].get(self.ROLES.get(role, ""))

    def reset(self, rows: list[dict]) -> None:
        self.beginResetModel()
        self._rows = list(rows)
        self.endResetModel()

    @Slot(result="QVariantList")
    def snapshot(self) -> list[dict]:
        """A plain list of row dicts, for the preview's local filtering."""
        return [dict(row) for row in self._rows]
