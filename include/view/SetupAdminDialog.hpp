#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;

class SetupAdminDialog final : public QDialog {
public:
    explicit SetupAdminDialog(QWidget* parent = nullptr);

    QString usuario() const;
    QString nombreCompleto() const;
    QString contrasena() const;
    void mostrarError(const QString& mensaje);

private:
    void validar();

    QLineEdit* inputUsuario_ = nullptr;
    QLineEdit* inputNombre_ = nullptr;
    QLineEdit* inputPassword_ = nullptr;
    QLineEdit* inputConfirmar_ = nullptr;
    QLabel* errUsuario_ = nullptr;
    QLabel* errNombre_ = nullptr;
    QLabel* errPassword_ = nullptr;
    QLabel* errConfirmar_ = nullptr;
    QLabel* labelError_ = nullptr;
    QPushButton* btnCrear_ = nullptr;
};
