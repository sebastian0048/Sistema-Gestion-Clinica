#include "controller/ClinicaController.hpp"
#include "factory/RepositorioFactory.hpp"
#include "storage/DemoDataSeeder.hpp"
#include "proxy/ClinicaControllerProxy.hpp"
#include "view/ClinicaWindow.hpp"
#include "view/LoginDialog.hpp"
#include "view/SetupAdminDialog.hpp"

#include <QApplication>
#include <QMessageBox>
#include <memory>
#include <string>

using namespace std;
namespace fs = filesystem;

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    // Motor de persistencia interno (SQLite3 por defecto; --demo usa data/demo/ separado).
    TipoPersistencia motor = TipoPersistencia::Sqlite;
    bool modoDemo = false;
    for (int i = 1; i < argc; ++i) {
        const string arg = argv[i];
        const string prefijo = "--storage=";
        if (arg == "--demo") {
            modoDemo = true;
        } else if (arg.rfind(prefijo, 0) == 0) {
            try {
                motor = RepositorioFactory::desdeTexto(arg.substr(prefijo.size()));
            } catch (const exception& ex) {
                QMessageBox::critical(nullptr, "Configuración", QString::fromStdString(ex.what()));
                return 1;
            }
        }
    }

    shared_ptr<ClinicaController> real;
    try {
        const fs::path carpeta = modoDemo ? (fs::path("data") / "demo") : "data";
        auto repo = RepositorioFactory::crear(motor, carpeta);
        real = make_shared<ClinicaController>(move(repo));
        if (modoDemo) {
            DemoDataSeeder::poblarSiEstaVacio(*real);
        }
    } catch (const exception& ex) {
        QMessageBox::critical(nullptr, "Error al iniciar", QString::fromStdString(ex.what()));
        return 1;
    }

    ClinicaControllerProxy proxy(real);

    // Primer arranque sin usuarios: solicitar creacion del primer Administrador
    while (proxy.requiereConfiguracionInicial()) {
        SetupAdminDialog setup;
        if (setup.exec() != QDialog::Accepted) {
            return 0;
        }
        try {
            proxy.configurarAdministradorInicial(
                setup.usuario().toStdString(),
                setup.nombreCompleto().toStdString(),
                setup.contrasena().toStdString());
        } catch (const exception& ex) {
            setup.mostrarError(QString::fromStdString(ex.what()));
        }
    }

    LoginDialog login;

    while (true) {
        login.limpiarContrasena();
        bool autenticado = false;
        while (!autenticado) {
            if (login.exec() != QDialog::Accepted) {
                return 0;
            }
            const string user = login.usuario().toStdString();
            int segRest = 0;
            if (proxy.estaBloqueado(user, &segRest)) {
                login.mostrarError(
                    QString("Demasiados intentos fallidos. Espere %1 segundos antes de reintentar.").arg(segRest));
                continue;
            }
            if (proxy.iniciarSesion(user, login.contrasena().toStdString())) {
                autenticado = true;
            } else if (proxy.estaBloqueado(user, &segRest)) {
                login.mostrarError(
                    QString("Cuenta bloqueada temporalmente por %1 segundos debido a intentos fallidos.").arg(segRest));
            } else {
                login.mostrarError("Usuario o contraseña incorrectos. Intente nuevamente.");
            }
        }

        ClinicaWindow ventana(proxy);
        ventana.show();
        app.exec();

        if (!ventana.solicitoCerrarSesion()) {
            break;
        }
        proxy.cerrarSesion();
    }

    return 0;
}
