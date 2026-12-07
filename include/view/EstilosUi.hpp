#pragma once

#include <QString>

// Hoja de estilos centralizada para desacoplar la presentacion visual de la logica de ventanas.
namespace EstilosUi {

inline QString hojaPrincipal() {
    return QStringLiteral(R"(
        QMainWindow, QWidget { background-color: #f1f5f9; color: #0f172a; font-family: 'Noto Sans', 'DejaVu Sans', sans-serif; font-size: 12px; }
        QLabel { color: #1e293b; background: transparent; }
        QCheckBox { color: #1e293b; background: transparent; spacing: 6px; }
        QFrame#headerBar { background-color: #0f4c5c; border-radius: 8px; }
        QLabel#headerTitle { color: #ffffff; font-size: 17px; font-weight: 700; }
        QLabel#headerSub { color: #e2e8f0; font-size: 12px; }
        QTabWidget::pane { border: 1px solid #cbd5e1; background: #ffffff; border-radius: 8px; padding: 6px; }
        QTabBar::tab {
            background: #e2e8f0; color: #1e293b; padding: 8px 16px; margin-right: 4px;
            border-top-left-radius: 6px; border-top-right-radius: 6px; font-weight: 600;
        }
        QTabBar::tab:selected { background: #ffffff; color: #0f4c5c; border: 1px solid #cbd5e1; border-bottom: none; }
        QGroupBox {
            font-weight: 600; color: #0f4c5c; border: 1px solid #cbd5e1; border-radius: 8px;
            margin-top: 10px; padding-top: 12px; background: #f8fafc;
        }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }
        QLineEdit, QComboBox, QDoubleSpinBox, QDateEdit {
            padding: 6px 8px; border: 1px solid #cbd5e1; border-radius: 5px;
            background: #ffffff; color: #0f172a;
        }
        QPushButton {
            background-color: #0f4c5c; color: #ffffff; border: none; border-radius: 5px;
            padding: 7px 14px; font-weight: 600;
        }
        QPushButton:hover { background-color: #136175; }
        QPushButton:disabled { background-color: #94a3b8; color: #f1f5f9; }
        QPushButton#btnSecundario { background-color: #e2e8f0; color: #0f172a; }
        QPushButton#btnSecundario:hover { background-color: #cbd5e1; }
        QPushButton#btnPeligro { background-color: #b91c1c; color: #ffffff; }
        QPushButton#btnPeligro:hover { background-color: #991b1b; }
        QPushButton#btnExito { background-color: #15803d; color: #ffffff; }
        QPushButton#btnExito:hover { background-color: #166534; }
        QTableWidget {
            border: 1px solid #cbd5e1; border-radius: 6px; gridline-color: #e2e8f0;
            background: #ffffff; alternate-background-color: #f8fafc; color: #0f172a;
            selection-background-color: #dbeafe; selection-color: #0f172a;
        }
        QTableWidget::item { color: #0f172a; padding: 4px; }
        QHeaderView::section {
            background-color: #0f4c5c; color: #ffffff; padding: 6px; border: none; font-weight: 600;
        }
        QFrame#metricCard { background: #f8fafc; border: 1px solid #cbd5e1; border-radius: 8px; }
        QLabel#metricLabel { color: #475569; font-size: 12px; font-weight: 600; }
        QLabel#metricValue { color: #0f4c5c; font-size: 22px; font-weight: 700; }
        QLabel#totalPreview { font-size: 14px; font-weight: 700; color: #0f4c5c; }
        QLabel#fieldError { color: #b91c1c; font-size: 11px; padding-left: 2px; }
        QStatusBar, QStatusBar QLabel { color: #334155; background: #e2e8f0; }
    )");
}

}  // namespace EstilosUi
