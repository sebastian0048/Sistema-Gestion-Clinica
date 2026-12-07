#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;

class LoginDialog final : public QDialog {
public:
    explicit LoginDialog(QWidget* parent = nullptr);

    QString usuario() const;
    QString contrasena() const;
    void limpiarContrasena();
    void mostrarError(const QString& mensaje);

private:
    QLineEdit* inputUsuario_ = nullptr;
    QLineEdit* inputPassword_ = nullptr;
    QLabel* labelError_ = nullptr;
};
