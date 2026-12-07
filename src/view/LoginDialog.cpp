#include "view/LoginDialog.hpp"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace std;

LoginDialog::LoginDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Sistema de Gestión Clínica - Inicio de sesión");
    setMinimumWidth(450);
    setStyleSheet(R"(
        QDialog, QWidget { background-color: #f4f7f9; color: #0f172a; font-family: 'Noto Sans', 'DejaVu Sans', sans-serif; font-size: 13px; }
        QLabel { color: #1e293b; background: transparent; }
        QLabel#titulo { font-size: 20px; font-weight: 700; color: #0f4c5c; }
        QLabel#subtitulo { font-size: 12px; color: #475569; }
        QLabel#error { color: #b91c1c; font-weight: 600; }
        QFrame#tarjeta { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 10px; }
        QLineEdit {
            padding: 8px 10px; border: 1px solid #cbd5e1; border-radius: 6px;
            background: #ffffff; color: #0f172a; font-size: 13px;
        }
        QLineEdit:focus { border: 1.5px solid #0f4c5c; }
        QPushButton#btnEntrar {
            background-color: #0f4c5c; color: #ffffff; border: none; border-radius: 6px;
            padding: 9px 20px; font-weight: 600; font-size: 13px;
        }
        QPushButton#btnEntrar:hover { background-color: #136175; }
        QPushButton#btnCancelar {
            background-color: #e2e8f0; color: #1e293b; border: none; border-radius: 6px;
            padding: 9px 16px; font-size: 13px;
        }
        QPushButton#btnCancelar:hover { background-color: #cbd5e1; }
    )");

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 22);
    root->setSpacing(14);

    auto* titulo = new QLabel("Sistema de Gestión Clínica", this);
    titulo->setObjectName("titulo");
    auto* subtitulo = new QLabel("Ingrese sus credenciales para acceder al sistema.", this);
    subtitulo->setObjectName("subtitulo");
    root->addWidget(titulo);
    root->addWidget(subtitulo);

    auto* tarjeta = new QFrame(this);
    tarjeta->setObjectName("tarjeta");
    auto* form = new QFormLayout(tarjeta);
    form->setContentsMargins(18, 18, 18, 18);
    form->setSpacing(12);

    inputUsuario_ = new QLineEdit(tarjeta);
    inputUsuario_->setPlaceholderText("Nombre de usuario");

    inputPassword_ = new QLineEdit(tarjeta);
    inputPassword_->setEchoMode(QLineEdit::Password);
    inputPassword_->setPlaceholderText("Contraseña");

    auto* passRow = new QHBoxLayout();
    passRow->setSpacing(6);
    passRow->setContentsMargins(0, 0, 0, 0);
    auto* btnVerPass = new QPushButton("Mostrar", tarjeta);
    btnVerPass->setObjectName("btnCancelar");
    btnVerPass->setCheckable(true);
    btnVerPass->setFocusPolicy(Qt::NoFocus);
    connect(btnVerPass, &QPushButton::toggled, this, [this, btnVerPass](bool visible) {
        inputPassword_->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);
        btnVerPass->setText(visible ? "Ocultar" : "Mostrar");
    });
    passRow->addWidget(inputPassword_, 1);
    passRow->addWidget(btnVerPass);

    form->addRow("Usuario:", inputUsuario_);
    form->addRow("Contraseña:", passRow);
    root->addWidget(tarjeta);

    labelError_ = new QLabel("", this);
    labelError_->setObjectName("error");
    labelError_->setWordWrap(true);
    labelError_->setVisible(false);
    root->addWidget(labelError_);

    auto* botones = new QHBoxLayout();
    botones->addStretch();
    auto* btnCancelar = new QPushButton("Salir", this);
    btnCancelar->setObjectName("btnCancelar");
    auto* btnEntrar = new QPushButton("Iniciar sesión", this);
    btnEntrar->setObjectName("btnEntrar");
    btnEntrar->setDefault(true);
    botones->addWidget(btnCancelar);
    botones->addWidget(btnEntrar);
    root->addLayout(botones);

    connect(btnCancelar, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnEntrar, &QPushButton::clicked, this, &QDialog::accept);
}

QString LoginDialog::usuario() const {
    return inputUsuario_->text().trimmed();
}

QString LoginDialog::contrasena() const {
    return inputPassword_->text();
}

void LoginDialog::limpiarContrasena() {
    inputPassword_->clear();
    labelError_->setVisible(false);
}

void LoginDialog::mostrarError(const QString& mensaje) {
    labelError_->setText(mensaje);
    labelError_->setVisible(true);
}
