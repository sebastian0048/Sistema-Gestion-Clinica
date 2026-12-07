#include "view/SetupAdminDialog.hpp"
#include "validation/ValidadorDatos.hpp"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace std;

SetupAdminDialog::SetupAdminDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Sistema de Gestión Clínica - Configuración inicial");
    setMinimumWidth(480);
    setStyleSheet(R"(
        QDialog, QWidget { background-color: #f4f7f9; color: #0f172a; font-family: 'Noto Sans', 'DejaVu Sans', sans-serif; font-size: 13px; }
        QLabel { color: #1e293b; background: transparent; }
        QLabel#titulo { font-size: 20px; font-weight: 700; color: #0f4c5c; }
        QLabel#subtitulo { font-size: 12px; color: #475569; }
        QLabel#fieldError { color: #b91c1c; font-size: 11px; }
        QLabel#error { color: #b91c1c; font-weight: 600; }
        QFrame#tarjeta { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 10px; }
        QLineEdit {
            padding: 7px 10px; border: 1px solid #cbd5e1; border-radius: 6px;
            background: #ffffff; color: #0f172a; font-size: 13px;
        }
        QLineEdit:focus { border: 1.5px solid #0f4c5c; }
        QPushButton#btnCrear {
            background-color: #0f4c5c; color: #ffffff; border: none; border-radius: 6px;
            padding: 9px 20px; font-weight: 600; font-size: 13px;
        }
        QPushButton#btnCrear:hover { background-color: #136175; }
        QPushButton#btnCrear:disabled { background-color: #94a3b8; color: #f1f5f9; }
        QPushButton#btnSec {
            background-color: #e2e8f0; color: #1e293b; border: none; border-radius: 6px;
            padding: 8px 14px; font-size: 13px;
        }
        QPushButton#btnSec:hover { background-color: #cbd5e1; }
    )");

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 22);
    root->setSpacing(12);

    auto* titulo = new QLabel("Configuración inicial", this);
    titulo->setObjectName("titulo");
    auto* subtitulo = new QLabel(
        "No existen usuarios registrados. Cree la cuenta de Administrador para comenzar.", this);
    subtitulo->setObjectName("subtitulo");
    subtitulo->setWordWrap(true);
    root->addWidget(titulo);
    root->addWidget(subtitulo);

    auto* tarjeta = new QFrame(this);
    tarjeta->setObjectName("tarjeta");
    auto* form = new QFormLayout(tarjeta);
    form->setContentsMargins(18, 18, 18, 18);
    form->setSpacing(8);

    auto envolver = [&](QWidget* campo, QLabel*& errOut) {
        auto* cont = new QWidget(tarjeta);
        auto* v = new QVBoxLayout(cont);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(2);
        errOut = new QLabel("", cont);
        errOut->setObjectName("fieldError");
        errOut->setMinimumHeight(15);
        v->addWidget(campo);
        v->addWidget(errOut);
        return cont;
    };

    inputUsuario_ = new QLineEdit(tarjeta);
    inputUsuario_->setPlaceholderText("Ej. administrador");
    inputNombre_ = new QLineEdit(tarjeta);
    inputNombre_->setPlaceholderText("Nombre completo");

    auto* passWrap = new QWidget(tarjeta);
    auto* passRow = new QHBoxLayout(passWrap);
    passRow->setContentsMargins(0, 0, 0, 0);
    passRow->setSpacing(6);
    inputPassword_ = new QLineEdit(passWrap);
    inputPassword_->setEchoMode(QLineEdit::Password);
    inputPassword_->setPlaceholderText("Mínimo 8 caracteres, letras y números");
    auto* btnVer = new QPushButton("Mostrar", passWrap);
    btnVer->setObjectName("btnSec");
    btnVer->setCheckable(true);
    btnVer->setFocusPolicy(Qt::NoFocus);
    passRow->addWidget(inputPassword_, 1);
    passRow->addWidget(btnVer);

    inputConfirmar_ = new QLineEdit(tarjeta);
    inputConfirmar_->setEchoMode(QLineEdit::Password);
    inputConfirmar_->setPlaceholderText("Repita la contraseña");

    connect(btnVer, &QPushButton::toggled, this, [this, btnVer](bool visible) {
        const auto modo = visible ? QLineEdit::Normal : QLineEdit::Password;
        inputPassword_->setEchoMode(modo);
        inputConfirmar_->setEchoMode(modo);
        btnVer->setText(visible ? "Ocultar" : "Mostrar");
    });

    form->addRow("Usuario:", envolver(inputUsuario_, errUsuario_));
    form->addRow("Nombre:", envolver(inputNombre_, errNombre_));
    form->addRow("Contraseña:", envolver(passWrap, errPassword_));
    form->addRow("Confirmar:", envolver(inputConfirmar_, errConfirmar_));
    root->addWidget(tarjeta);

    labelError_ = new QLabel("", this);
    labelError_->setObjectName("error");
    labelError_->setWordWrap(true);
    labelError_->setVisible(false);
    root->addWidget(labelError_);

    auto* botones = new QHBoxLayout();
    botones->addStretch();
    auto* btnSalir = new QPushButton("Salir", this);
    btnSalir->setObjectName("btnSec");
    btnCrear_ = new QPushButton("Crear administrador", this);
    btnCrear_->setObjectName("btnCrear");
    btnCrear_->setDefault(true);
    btnCrear_->setEnabled(false);
    botones->addWidget(btnSalir);
    botones->addWidget(btnCrear_);
    root->addLayout(botones);

    auto val = [this]() { validar(); };
    connect(inputUsuario_, &QLineEdit::textChanged, this, [val](const QString&) { val(); });
    connect(inputNombre_, &QLineEdit::textChanged, this, [val](const QString&) { val(); });
    connect(inputPassword_, &QLineEdit::textChanged, this, [val](const QString&) { val(); });
    connect(inputConfirmar_, &QLineEdit::textChanged, this, [val](const QString&) { val(); });

    connect(btnSalir, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnCrear_, &QPushButton::clicked, this, &QDialog::accept);
    validar();
}

void SetupAdminDialog::validar() {
    bool ok = true;
    const string u = inputUsuario_->text().trimmed().toStdString();
    const QString nom = inputNombre_->text().trimmed();
    const string p = inputPassword_->text().toStdString();
    const QString conf = inputConfirmar_->text();

    if (!ValidadorDatos::esUsernameValido(u)) {
        errUsuario_->setText("3 a 32 caracteres sin espacios");
        ok = false;
    } else {
        errUsuario_->setText("");
    }

    if (nom.isEmpty()) {
        errNombre_->setText("Ingrese el nombre completo");
        ok = false;
    } else {
        errNombre_->setText("");
    }

    if (!ValidadorDatos::esPasswordFuerte(p)) {
        errPassword_->setText("Mínimo 8 caracteres con letras y números");
        ok = false;
    } else {
        errPassword_->setText("");
    }

    if (conf.isEmpty() || conf != inputPassword_->text()) {
        errConfirmar_->setText("Las contraseñas no coinciden");
        ok = false;
    } else {
        errConfirmar_->setText("");
    }

    btnCrear_->setEnabled(ok);
}

QString SetupAdminDialog::usuario() const { return inputUsuario_->text().trimmed(); }
QString SetupAdminDialog::nombreCompleto() const { return inputNombre_->text().trimmed(); }
QString SetupAdminDialog::contrasena() const { return inputPassword_->text(); }

void SetupAdminDialog::mostrarError(const QString& mensaje) {
    labelError_->setText(mensaje);
    labelError_->setVisible(true);
}
