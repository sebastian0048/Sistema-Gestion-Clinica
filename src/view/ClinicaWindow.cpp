#include "view/ClinicaWindow.hpp"
#include "view/EstilosUi.hpp"
#include "validation/ValidadorDatos.hpp"

#include <QAbstractItemView>
#include <QBrush>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSet>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>

using namespace std;

namespace {

QFrame* crearTarjetaMetrica(const QString& titulo, QLabel*& valorOut, QWidget* parent) {
    auto* frame = new QFrame(parent);
    frame->setObjectName("metricCard");
    auto* lay = new QVBoxLayout(frame);
    lay->setContentsMargins(16, 12, 16, 12);
    auto* lblTit = new QLabel(titulo, frame);
    lblTit->setObjectName("metricLabel");
    valorOut = new QLabel("0", frame);
    valorOut->setObjectName("metricValue");
    lay->addWidget(lblTit);
    lay->addWidget(valorOut);
    return frame;
}

}  // namespace

ClinicaWindow::ClinicaWindow(ClinicaControllerProxy& servicio, QWidget* parent)
    : QMainWindow(parent), servicio_(servicio) {
    setWindowTitle("Sistema de Gestión Clínica");
    resize(1280, 760);

    setStyleSheet(EstilosUi::hojaPrincipal());

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(14, 14, 14, 10);
    root->setSpacing(10);

    // Barra superior
    auto* header = new QFrame(central);
    header->setObjectName("headerBar");
    auto* hLay = new QHBoxLayout(header);
    hLay->setContentsMargins(16, 10, 16, 10);

    auto* titleBox = new QVBoxLayout();
    auto* lblTitulo = new QLabel("Sistema de Gestión Clínica", header);
    lblTitulo->setObjectName("headerTitle");
    const auto& user = *servicio_.usuarioActual();
    auto* lblSub = new QLabel(
        QString("%1 - %2")
            .arg(QString::fromStdString(user.nombreCompleto),
                 QString::fromStdString(rolATexto(user.rol))),
        header);
    lblSub->setObjectName("headerSub");
    titleBox->addWidget(lblTitulo);
    titleBox->addWidget(lblSub);
    hLay->addLayout(titleBox);
    hLay->addStretch();

    btnDeshacer_ = new QPushButton("Deshacer", header);
    btnDeshacer_->setObjectName("btnSecundario");
    btnDeshacer_->setEnabled(false);
    connect(btnDeshacer_, &QPushButton::clicked, this, [this]() {
        try {
            const string desc = servicio_.deshacerUltimaOperacion();
            statusBar()->showMessage(QString::fromStdString("Operación revertida: " + desc), 5000);
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Deshacer", QString::fromStdString(ex.what()));
        }
    });
    hLay->addWidget(btnDeshacer_);

    auto* btnCambiarClave = new QPushButton("Cambiar contraseña", header);
    btnCambiarClave->setObjectName("btnSecundario");
    connect(btnCambiarClave, &QPushButton::clicked, this, [this]() {
        QDialog dlg(this);
        dlg.setWindowTitle("Cambiar contraseña");
        dlg.setMinimumWidth(380);
        auto* v = new QVBoxLayout(&dlg);
        auto* f = new QFormLayout();
        auto* inActual = new QLineEdit(&dlg);
        inActual->setEchoMode(QLineEdit::Password);
        auto* inNueva = new QLineEdit(&dlg);
        inNueva->setEchoMode(QLineEdit::Password);
        inNueva->setPlaceholderText("Mínimo 8 caracteres, letras y números");
        auto* inConf = new QLineEdit(&dlg);
        inConf->setEchoMode(QLineEdit::Password);
        f->addRow("Contraseña actual:", inActual);
        f->addRow("Nueva contraseña:", inNueva);
        f->addRow("Confirmar nueva:", inConf);
        v->addLayout(f);
        auto* h = new QHBoxLayout();
        h->addStretch();
        auto* bCan = new QPushButton("Cancelar", &dlg);
        bCan->setObjectName("btnSecundario");
        auto* bOk = new QPushButton("Actualizar", &dlg);
        h->addWidget(bCan);
        h->addWidget(bOk);
        v->addLayout(h);
        connect(bCan, &QPushButton::clicked, &dlg, &QDialog::reject);
        connect(bOk, &QPushButton::clicked, &dlg, &QDialog::accept);
        if (dlg.exec() != QDialog::Accepted) return;
        if (inNueva->text() != inConf->text()) {
            QMessageBox::warning(this, "Contraseña", "La confirmación no coincide con la nueva contraseña.");
            return;
        }
        try {
            servicio_.cambiarPasswordPropia(inActual->text().toStdString(), inNueva->text().toStdString());
            QMessageBox::information(this, "Contraseña", "Contraseña actualizada correctamente.");
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Contraseña", QString::fromStdString(ex.what()));
        }
    });
    hLay->addWidget(btnCambiarClave);

    btnCerrarSesion_ = new QPushButton("Cerrar sesión", header);
    btnCerrarSesion_->setObjectName("btnSecundario");
    connect(btnCerrarSesion_, &QPushButton::clicked, this, [this]() {
        const auto resp = QMessageBox::question(
            this, "Cerrar sesión",
            "¿Desea cerrar la sesión actual y volver a la pantalla de acceso?");
        if (resp == QMessageBox::Yes) {
            cerrarSesionSolicitado_ = true;
            close();
        }
    });
    hLay->addWidget(btnCerrarSesion_);
    root->addWidget(header);

    // Pestanas principales (Auditoria y usuarios solo se agrega para Administrador)
    tabs_ = new QTabWidget(central);
    tabs_->addTab(crearPestanaConsultas(), "Consultas");
    tabs_->addTab(crearPestanaPacientes(), "Pacientes e historial");
    tabs_->addTab(crearPestanaMedicos(), "Médicos");
    tabs_->addTab(crearPestanaCaja(), "Caja y reportes");
    if (servicio_.esAdministrador()) {
        tabs_->addTab(crearPestanaAdmin(), "Auditoría y usuarios");
    }
    root->addWidget(tabs_, 1);

    setCentralWidget(central);
    labelEstadoBarra_ = new QLabel("Listo", this);
    statusBar()->addPermanentWidget(labelEstadoBarra_);

    servicio_.agregarObservador(this);
    refrescarTodo();
}

ClinicaWindow::~ClinicaWindow() {
    servicio_.quitarObservador(this);
}

void ClinicaWindow::alCambiarClinica(const EventoClinica& evento) {
    labelEstadoBarra_->setText(
        QString::fromStdString("Última actividad: " + evento.detalle));
    refrescarTodo();
}

QWidget* ClinicaWindow::crearPestanaConsultas() {
    auto* widget = new QWidget(this);
    auto* layout = new QHBoxLayout(widget);
    layout->setSpacing(12);

    // Panel izquierdo: formulario
    auto* grpForm = new QGroupBox("Nueva consulta", widget);
    grpForm->setFixedWidth(365);
    auto* fLay = new QVBoxLayout(grpForm);
    auto* form = new QFormLayout();
    form->setSpacing(8);

    comboPaciente_ = new QComboBox(grpForm);
    comboMedico_ = new QComboBox(grpForm);
    spinTarifaBase_ = new QDoubleSpinBox(grpForm);
    spinTarifaBase_->setRange(1.0, 50000.0);
    spinTarifaBase_->setDecimals(2);
    spinTarifaBase_->setPrefix("S/ ");
    spinTarifaBase_->setValue(100.0);

    comboSeguro_ = new QComboBox(grpForm);
    comboSeguro_->addItem("Particular", static_cast<int>(TipoSeguro::Particular));
    comboSeguro_->addItem("Seguro privado, 20% desc.", static_cast<int>(TipoSeguro::SeguroPrivado));
    comboSeguro_->addItem("SIS, 50% desc.", static_cast<int>(TipoSeguro::Sis));

    chkAdultoMayor_ = new QCheckBox("Descuento adulto mayor, -10%", grpForm);
    chkEmergencia_ = new QCheckBox("Atención de emergencia, +15%", grpForm);
    chkLaboratorio_ = new QCheckBox("Copago de laboratorio, +S/ 25.00", grpForm);

    inputObs_ = new QLineEdit(grpForm);
    inputObs_->setPlaceholderText("Motivo de consulta u observaciones");

    labelTotalPreview_ = new QLabel("Total estimado: S/ 100.00", grpForm);
    labelTotalPreview_->setObjectName("totalPreview");

    form->addRow("Paciente:", comboPaciente_);
    form->addRow("Médico:", comboMedico_);
    form->addRow("Tarifa base:", spinTarifaBase_);
    form->addRow("Seguro:", comboSeguro_);
    form->addRow("Notas:", inputObs_);

    fLay->addLayout(form);
    fLay->addWidget(new QLabel("Adicionales y descuentos:", grpForm));
    fLay->addWidget(chkAdultoMayor_);
    fLay->addWidget(chkEmergencia_);
    fLay->addWidget(chkLaboratorio_);
    fLay->addSpacing(6);
    fLay->addWidget(labelTotalPreview_);
    fLay->addSpacing(6);

    btnGuardarConsulta_ = new QPushButton("Registrar consulta", grpForm);
    btnCancelarEdicion_ = new QPushButton("Cancelar edición", grpForm);
    btnCancelarEdicion_->setObjectName("btnSecundario");
    btnCancelarEdicion_->setVisible(false);
    fLay->addWidget(btnGuardarConsulta_);
    fLay->addWidget(btnCancelarEdicion_);
    fLay->addStretch();

    auto recalcular = [this]() { actualizarVistaPreviaTarifa(); };
    connect(comboPaciente_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (consultaEditandoId_ > 0) return;
        const int pid = comboPaciente_->currentData().toInt();
        for (const auto& p : servicio_.listarPacientes()) {
            if (p.id == pid) {
                const int edad = ValidadorDatos::calcularEdadAnios(p.fechaNacimiento);
                chkAdultoMayor_->setChecked(edad >= 60);
                break;
            }
        }
    });
    connect(spinTarifaBase_, &QDoubleSpinBox::valueChanged, this, [recalcular](double) { recalcular(); });
    connect(comboSeguro_, &QComboBox::currentIndexChanged, this, [recalcular](int) { recalcular(); });
    connect(chkAdultoMayor_, &QCheckBox::toggled, this, [recalcular](bool) { recalcular(); });
    connect(chkEmergencia_, &QCheckBox::toggled, this, [recalcular](bool) { recalcular(); });
    connect(chkLaboratorio_, &QCheckBox::toggled, this, [recalcular](bool) { recalcular(); });

    connect(btnGuardarConsulta_, &QPushButton::clicked, this, [this]() {
        try {
            if (comboPaciente_->count() == 0) {
                QMessageBox::information(this, "Pacientes",
                                         "Registre primero un paciente en la pestana 'Pacientes e Historial'.");
                tabs_->setCurrentIndex(1);
                return;
            }
            const int pid = comboPaciente_->currentData().toInt();
            const int mid = comboMedico_->currentData().toInt();
            const double base = spinTarifaBase_->value();
            const auto opciones = leerOpcionesTarifa();
            const string obs = inputObs_->text().trimmed().toStdString();

            if (consultaEditandoId_ > 0) {
                servicio_.actualizarConsulta(consultaEditandoId_, mid, base, opciones, obs);
                consultaEditandoId_ = 0;
                btnGuardarConsulta_->setText("Registrar consulta");
                btnCancelarEdicion_->setVisible(false);
                comboPaciente_->setEnabled(true);
            } else {
                servicio_.registrarConsulta(pid, mid, base, opciones, obs);
            }
            inputObs_->clear();
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Error", QString::fromStdString(ex.what()));
        }
    });

    connect(btnCancelarEdicion_, &QPushButton::clicked, this, [this]() {
        consultaEditandoId_ = 0;
        btnGuardarConsulta_->setText("Registrar consulta");
        btnCancelarEdicion_->setVisible(false);
        comboPaciente_->setEnabled(true);
        inputObs_->clear();
    });

    // Panel derecho: filtros + tabla + acciones
    auto* rightBox = new QVBoxLayout();
    auto* filtroBar = new QHBoxLayout();
    filtroTexto_ = new QLineEdit(widget);
    filtroTexto_->setPlaceholderText("Buscar por nombre o DNI...");
    filtroEspecialidad_ = new QComboBox(widget);
    filtroSeguro_ = new QComboBox(widget);
    filtroSeguro_->addItems({"Todos", "Particular", "Seguro privado", "SIS"});
    filtroEstado_ = new QComboBox(widget);
    filtroEstado_->addItems({"Todos", "Programada", "Atendida", "Cancelada"});

    filtroBar->addWidget(filtroTexto_, 2);
    filtroBar->addWidget(filtroEspecialidad_, 1);
    filtroBar->addWidget(filtroSeguro_, 1);
    filtroBar->addWidget(filtroEstado_, 1);
    rightBox->addLayout(filtroBar);

    tablaConsultas_ = new QTableWidget(widget);
    tablaConsultas_->setColumnCount(9);
    tablaConsultas_->setHorizontalHeaderLabels(
        {"ID", "Fecha", "Paciente", "Especialidad", "Seguro", "Adicionales", "Base S/", "Total S/", "Estado"});
    tablaConsultas_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tablaConsultas_->setSelectionMode(QAbstractItemView::SingleSelection);
    tablaConsultas_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaConsultas_->setAlternatingRowColors(true);
    tablaConsultas_->verticalHeader()->setVisible(false);
    auto* hdrCons = tablaConsultas_->horizontalHeader();
    hdrCons->setSectionResizeMode(QHeaderView::Interactive);
    hdrCons->setSectionResizeMode(2, QHeaderView::Stretch);
    hdrCons->setSectionResizeMode(5, QHeaderView::Stretch);
    tablaConsultas_->setColumnWidth(0, 44);
    tablaConsultas_->setColumnWidth(1, 130);
    tablaConsultas_->setColumnWidth(3, 135);
    tablaConsultas_->setColumnWidth(4, 110);
    tablaConsultas_->setColumnWidth(6, 72);
    tablaConsultas_->setColumnWidth(7, 72);
    tablaConsultas_->setColumnWidth(8, 92);
    rightBox->addWidget(tablaConsultas_, 1);

    auto* acciones = new QHBoxLayout();
    btnEditar_ = new QPushButton("Editar", widget);
    btnEditar_->setObjectName("btnSecundario");
    btnAtender_ = new QPushButton("Marcar atendida", widget);
    btnAtender_->setObjectName("btnExito");
    btnCancelarCita_ = new QPushButton("Cancelar cita", widget);
    btnCancelarCita_->setObjectName("btnSecundario");
    btnEliminar_ = new QPushButton("Eliminar", widget);
    btnEliminar_->setObjectName("btnPeligro");
    btnEliminar_->setVisible(servicio_.esAdministrador());

    acciones->addWidget(btnEditar_);
    acciones->addWidget(btnAtender_);
    acciones->addWidget(btnCancelarCita_);
    acciones->addStretch();
    acciones->addWidget(btnEliminar_);
    rightBox->addLayout(acciones);

    timerFiltroConsultas_ = new QTimer(this);
    timerFiltroConsultas_->setSingleShot(true);
    timerFiltroConsultas_->setInterval(75);
    connect(timerFiltroConsultas_, &QTimer::timeout, this, [this]() { refrescarTablaConsultas(); });

    auto filtrar = [this]() { refrescarTablaConsultas(); };
    connect(filtroTexto_, &QLineEdit::textChanged, this, [this](const QString&) {
        timerFiltroConsultas_->start();
    });
    connect(filtroEspecialidad_, &QComboBox::currentIndexChanged, this, [filtrar](int) { filtrar(); });
    connect(filtroSeguro_, &QComboBox::currentIndexChanged, this, [filtrar](int) { filtrar(); });
    connect(filtroEstado_, &QComboBox::currentIndexChanged, this, [filtrar](int) { filtrar(); });

    connect(btnEditar_, &QPushButton::clicked, this, [this]() {
        const int id = idConsultaSeleccionada();
        if (id <= 0) return;
        for (const auto& c : servicio_.listarConsultas()) {
            if (c.id == id) {
                if (c.estado != EstadoConsulta::Programada) {
                    QMessageBox::information(this, "Editar", "Solo se pueden editar consultas Programadas.");
                    return;
                }
                consultaEditandoId_ = id;
                const int idxP = comboPaciente_->findData(c.pacienteId);
                if (idxP >= 0) comboPaciente_->setCurrentIndex(idxP);
                comboPaciente_->setEnabled(false);
                const int idxM = comboMedico_->findData(c.medicoId);
                if (idxM >= 0) comboMedico_->setCurrentIndex(idxM);
                spinTarifaBase_->setValue(c.montoBase);
                try {
                    const auto tipoSeg = TarifaStrategyFactory::desdeTexto(c.aseguradora);
                    const int idxS = comboSeguro_->findData(static_cast<int>(tipoSeg));
                    if (idxS >= 0) comboSeguro_->setCurrentIndex(idxS);
                } catch (...) {}
                chkAdultoMayor_->setChecked(c.modificadores.find("Adulto mayor") != string::npos);
                chkEmergencia_->setChecked(c.modificadores.find("Emergencia") != string::npos);
                chkLaboratorio_->setChecked(c.modificadores.find("Laboratorio") != string::npos);
                inputObs_->setText(QString::fromStdString(c.observaciones));
                btnGuardarConsulta_->setText("Guardar cambios");
                btnCancelarEdicion_->setVisible(true);
                actualizarVistaPreviaTarifa();
                return;
            }
        }
    });

    connect(btnAtender_, &QPushButton::clicked, this, [this]() {
        const int id = idConsultaSeleccionada();
        if (id <= 0) return;
        try {
            servicio_.cambiarEstadoConsulta(id, EstadoConsulta::Atendida);
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Estado", QString::fromStdString(ex.what()));
        }
    });

    connect(btnCancelarCita_, &QPushButton::clicked, this, [this]() {
        const int id = idConsultaSeleccionada();
        if (id <= 0) return;
        try {
            servicio_.cambiarEstadoConsulta(id, EstadoConsulta::Cancelada);
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Estado", QString::fromStdString(ex.what()));
        }
    });

    connect(btnEliminar_, &QPushButton::clicked, this, [this]() {
        const int id = idConsultaSeleccionada();
        if (id <= 0) return;
        const auto resp = QMessageBox::question(
            this, "Confirmar eliminación",
            QString("¿Desea eliminar la consulta #%1? Podrá revertir esta acción con Deshacer.").arg(id));
        if (resp != QMessageBox::Yes) return;
        try {
            servicio_.eliminarConsulta(id);
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Permiso denegado", QString::fromStdString(ex.what()));
        }
    });

    layout->addWidget(grpForm);
    layout->addLayout(rightBox, 1);
    return widget;
}

QWidget* ClinicaWindow::crearPestanaPacientes() {
    auto* widget = new QWidget(this);
    auto* lay = new QVBoxLayout(widget);

    auto* grp = new QGroupBox("Registrar nuevo paciente", widget);
    auto* row = new QHBoxLayout(grp);
    row->setSpacing(10);

    auto crearCampo = [&](QWidget* editor, QLabel*& errOut, int stretch) {
        auto* col = new QVBoxLayout();
        col->setSpacing(3);
        col->setContentsMargins(0, 0, 0, 0);
        errOut = new QLabel("", grp);
        errOut->setObjectName("fieldError");
        errOut->setMinimumHeight(16);
        col->addWidget(editor);
        col->addWidget(errOut);
        row->addLayout(col, stretch);
    };

    inputPacDni_ = new QLineEdit(grp);
    inputPacDni_->setPlaceholderText("DNI de 8 dígitos");
    inputPacDni_->setMaxLength(8);
    inputPacDni_->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d{0,8}$"), inputPacDni_));

    inputPacNombre_ = new QLineEdit(grp);
    inputPacNombre_->setPlaceholderText("Nombre completo");

    inputPacFechaNac_ = new QDateEdit(QDate(1995, 1, 1), grp);
    inputPacFechaNac_->setDisplayFormat("yyyy-MM-dd");
    inputPacFechaNac_->setCalendarPopup(true);
    inputPacFechaNac_->setMaximumDate(QDate::currentDate());
    inputPacFechaNac_->setMinimumDate(QDate::currentDate().addYears(-125));
    inputPacFechaNac_->setToolTip("Fecha de nacimiento");

    inputPacTel_ = new QLineEdit(grp);
    inputPacTel_->setPlaceholderText("Teléfono opcional");

    inputPacCorreo_ = new QLineEdit(grp);
    inputPacCorreo_->setPlaceholderText("Correo opcional");

    crearCampo(inputPacDni_, errPacDni_, 1);
    crearCampo(inputPacNombre_, errPacNombre_, 2);
    crearCampo(inputPacFechaNac_, errPacFecha_, 1);
    crearCampo(inputPacTel_, errPacTel_, 1);
    crearCampo(inputPacCorreo_, errPacCorreo_, 2);

    auto* colBtn = new QVBoxLayout();
    colBtn->setSpacing(3);
    colBtn->setContentsMargins(0, 0, 0, 0);
    auto* btnRowPac = new QHBoxLayout();
    btnRowPac->setSpacing(6);
    btnRegistrarPaciente_ = new QPushButton("Registrar paciente", grp);
    btnRegistrarPaciente_->setEnabled(false);
    btnCancelarEdicionPac_ = new QPushButton("Cancelar", grp);
    btnCancelarEdicionPac_->setObjectName("btnSecundario");
    btnCancelarEdicionPac_->setVisible(false);
    btnRowPac->addWidget(btnRegistrarPaciente_);
    btnRowPac->addWidget(btnCancelarEdicionPac_);
    auto* spacerErr = new QLabel("", grp);
    spacerErr->setMinimumHeight(16);
    colBtn->addLayout(btnRowPac);
    colBtn->addWidget(spacerErr);
    row->addLayout(colBtn);
    lay->addWidget(grp);

    auto validar = [this]() { validarFormularioPaciente(); };
    connect(inputPacDni_, &QLineEdit::textChanged, this, [validar](const QString&) { validar(); });
    connect(inputPacNombre_, &QLineEdit::textChanged, this, [validar](const QString&) { validar(); });
    connect(inputPacFechaNac_, &QDateEdit::dateChanged, this, [validar](const QDate&) { validar(); });
    connect(inputPacTel_, &QLineEdit::textChanged, this, [validar](const QString&) { validar(); });
    connect(inputPacCorreo_, &QLineEdit::textChanged, this, [validar](const QString&) { validar(); });

    auto limpiarFormPaciente = [this]() {
        pacienteEditandoId_ = 0;
        inputPacDni_->setEnabled(true);
        inputPacDni_->clear();
        inputPacNombre_->clear();
        inputPacFechaNac_->setDate(QDate(1995, 1, 1));
        inputPacTel_->clear();
        inputPacCorreo_->clear();
        btnRegistrarPaciente_->setText("Registrar paciente");
        btnCancelarEdicionPac_->setVisible(false);
    };

    connect(btnCancelarEdicionPac_, &QPushButton::clicked, this, [limpiarFormPaciente]() {
        limpiarFormPaciente();
    });

    connect(btnRegistrarPaciente_, &QPushButton::clicked, this, [this, limpiarFormPaciente]() {
        try {
            if (pacienteEditandoId_ > 0) {
                Paciente p;
                p.id = pacienteEditandoId_;
                p.dni = inputPacDni_->text().trimmed().toStdString();
                p.nombre = inputPacNombre_->text().trimmed().toStdString();
                p.fechaNacimiento = inputPacFechaNac_->date().toString("yyyy-MM-dd").toStdString();
                p.telefono = inputPacTel_->text().trimmed().toStdString();
                p.correo = inputPacCorreo_->text().trimmed().toStdString();
                servicio_.actualizarPaciente(p);
            } else {
                servicio_.registrarPaciente(inputPacDni_->text().trimmed().toStdString(),
                                            inputPacNombre_->text().trimmed().toStdString(),
                                            inputPacFechaNac_->date().toString("yyyy-MM-dd").toStdString(),
                                            inputPacTel_->text().trimmed().toStdString(),
                                            inputPacCorreo_->text().trimmed().toStdString());
            }
            limpiarFormPaciente();
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Paciente", QString::fromStdString(ex.what()));
        }
    });

    filtroPacientes_ = new QLineEdit(widget);
    filtroPacientes_->setPlaceholderText("Buscar paciente por nombre o DNI...");
    timerFiltroPacientes_ = new QTimer(this);
    timerFiltroPacientes_->setSingleShot(true);
    timerFiltroPacientes_->setInterval(75);
    connect(timerFiltroPacientes_, &QTimer::timeout, this, [this]() { refrescarTablaPacientes(); });
    connect(filtroPacientes_, &QLineEdit::textChanged, this, [this](const QString&) {
        timerFiltroPacientes_->start();
    });
    lay->addWidget(filtroPacientes_);

    auto* splitter = new QSplitter(Qt::Horizontal, widget);

    tablaPacientes_ = new QTableWidget(splitter);
    tablaPacientes_->setColumnCount(7);
    tablaPacientes_->setHorizontalHeaderLabels(
        {"ID", "DNI", "Nombre", "Nacimiento", "Edad", "Teléfono", "Correo electrónico"});
    tablaPacientes_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tablaPacientes_->setSelectionMode(QAbstractItemView::SingleSelection);
    tablaPacientes_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaPacientes_->horizontalHeader()->setStretchLastSection(true);
    tablaPacientes_->verticalHeader()->setVisible(false);

    auto* panelHist = new QWidget(splitter);
    auto* layHist = new QVBoxLayout(panelHist);
    layHist->setContentsMargins(0, 0, 0, 0);
    layHist->setSpacing(6);
    labelTituloHistorial_ = new QLabel("Seleccione un paciente para ver su historial de consultas.", panelHist);
    labelTituloHistorial_->setStyleSheet("color: #475569; font-weight: 600;");
    tablaHistorialPac_ = new QTableWidget(panelHist);
    tablaHistorialPac_->setColumnCount(5);
    tablaHistorialPac_->setHorizontalHeaderLabels({"Consulta", "Fecha", "Especialidad", "Total S/", "Estado"});
    tablaHistorialPac_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaHistorialPac_->horizontalHeader()->setStretchLastSection(true);
    tablaHistorialPac_->verticalHeader()->setVisible(false);
    layHist->addWidget(labelTituloHistorial_);
    layHist->addWidget(tablaHistorialPac_, 1);

    connect(tablaPacientes_, &QTableWidget::itemSelectionChanged, this, [this]() {
        refrescarHistorialPaciente();
    });

    splitter->addWidget(tablaPacientes_);
    splitter->addWidget(panelHist);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    lay->addWidget(splitter, 1);

    auto* accPac = new QHBoxLayout();
    btnEditarPaciente_ = new QPushButton("Editar paciente", widget);
    btnEditarPaciente_->setObjectName("btnSecundario");
    accPac->addWidget(btnEditarPaciente_);
    accPac->addStretch();
    btnEliminarPaciente_ = new QPushButton("Eliminar paciente", widget);
    btnEliminarPaciente_->setObjectName("btnPeligro");
    btnEliminarPaciente_->setVisible(servicio_.esAdministrador());
    accPac->addWidget(btnEliminarPaciente_);
    lay->addLayout(accPac);

    connect(btnEditarPaciente_, &QPushButton::clicked, this, [this]() {
        const int fila = tablaPacientes_->currentRow();
        if (fila < 0) {
            QMessageBox::information(this, "Editar paciente", "Seleccione un paciente de la tabla.");
            return;
        }
        const int pid = tablaPacientes_->item(fila, 0)->text().toInt();
        for (const auto& p : servicio_.listarPacientes()) {
            if (p.id == pid) {
                pacienteEditandoId_ = p.id;
                inputPacDni_->setText(QString::fromStdString(p.dni));
                inputPacDni_->setEnabled(servicio_.esAdministrador());
                inputPacNombre_->setText(QString::fromStdString(p.nombre));
                const QDate f = QDate::fromString(QString::fromStdString(p.fechaNacimiento), "yyyy-MM-dd");
                if (f.isValid()) inputPacFechaNac_->setDate(f);
                inputPacTel_->setText(QString::fromStdString(p.telefono));
                inputPacCorreo_->setText(QString::fromStdString(p.correo));
                btnRegistrarPaciente_->setText("Guardar cambios");
                btnCancelarEdicionPac_->setVisible(true);
                validarFormularioPaciente();
                return;
            }
        }
    });

    connect(btnEliminarPaciente_, &QPushButton::clicked, this, [this]() {
        const int fila = tablaPacientes_->currentRow();
        if (fila < 0) {
            QMessageBox::information(this, "Eliminar paciente", "Seleccione un paciente de la tabla.");
            return;
        }
        const int pid = tablaPacientes_->item(fila, 0)->text().toInt();
        const QString nombre = tablaPacientes_->item(fila, 2)->text();
        const auto resp = QMessageBox::question(
            this, "Confirmar eliminación",
            QString("¿Desea eliminar al paciente %1?").arg(nombre));
        if (resp != QMessageBox::Yes) return;
        try {
            servicio_.eliminarPaciente(pid);
        } catch (const exception& ex) {
            QMessageBox::warning(this, "No se puede eliminar", QString::fromStdString(ex.what()));
        }
    });

    validarFormularioPaciente();
    return widget;
}

QWidget* ClinicaWindow::crearPestanaMedicos() {
    auto* widget = new QWidget(this);
    auto* lay = new QVBoxLayout(widget);

    if (servicio_.esAdministrador()) {
        auto* grp = new QGroupBox("Registrar o editar médico", widget);
        auto* row = new QHBoxLayout(grp);
        row->setSpacing(10);

        auto crearCampoMed = [&](QWidget* editor, QLabel*& errOut, int stretch) {
            auto* col = new QVBoxLayout();
            col->setSpacing(3);
            col->setContentsMargins(0, 0, 0, 0);
            errOut = new QLabel("", grp);
            errOut->setObjectName("fieldError");
            errOut->setMinimumHeight(16);
            col->addWidget(editor);
            col->addWidget(errOut);
            row->addLayout(col, stretch);
        };

        inputMedCmp_ = new QLineEdit(grp);
        inputMedCmp_->setPlaceholderText("CMP, ej. CMP-78450");
        inputMedNombre_ = new QLineEdit(grp);
        inputMedNombre_->setPlaceholderText("Nombre completo del médico");
        comboMedEspecialidad_ = new QComboBox(grp);
        comboMedEspecialidad_->setEditable(true);
        comboMedEspecialidad_->addItems({
            "Medicina General", "Cardiología", "Pediatría", "Traumatología",
            "Dermatología", "Ginecología", "Neurología", "Oftalmología",
            "Otorrinolaringología", "Endocrinología"
        });
        comboMedEspecialidad_->setCurrentText("");
        if (comboMedEspecialidad_->lineEdit()) {
            comboMedEspecialidad_->lineEdit()->setPlaceholderText("Especialidad");
        }

        crearCampoMed(inputMedCmp_, errMedCmp_, 1);
        crearCampoMed(inputMedNombre_, errMedNombre_, 2);
        crearCampoMed(comboMedEspecialidad_, errMedEsp_, 2);

        auto* colBtn = new QVBoxLayout();
        colBtn->setSpacing(3);
        colBtn->setContentsMargins(0, 0, 0, 0);
        auto* btnRowMed = new QHBoxLayout();
        btnRowMed->setSpacing(6);
        btnRegistrarMedico_ = new QPushButton("Registrar médico", grp);
        btnRegistrarMedico_->setEnabled(false);
        btnCancelarEdicionMed_ = new QPushButton("Cancelar", grp);
        btnCancelarEdicionMed_->setObjectName("btnSecundario");
        btnCancelarEdicionMed_->setVisible(false);
        btnRowMed->addWidget(btnRegistrarMedico_);
        btnRowMed->addWidget(btnCancelarEdicionMed_);
        auto* spBtn = new QLabel("", grp);
        spBtn->setMinimumHeight(16);
        colBtn->addLayout(btnRowMed);
        colBtn->addWidget(spBtn);
        row->addLayout(colBtn);
        lay->addWidget(grp);

        auto valMed = [this]() { validarFormularioMedico(); };
        connect(inputMedCmp_, &QLineEdit::textChanged, this, [valMed](const QString&) { valMed(); });
        connect(inputMedNombre_, &QLineEdit::textChanged, this, [valMed](const QString&) { valMed(); });
        connect(comboMedEspecialidad_, &QComboBox::currentTextChanged, this, [valMed](const QString&) { valMed(); });

        auto limpiarMed = [this]() {
            medicoEditandoId_ = 0;
            inputMedCmp_->clear();
            inputMedNombre_->clear();
            comboMedEspecialidad_->setCurrentText("");
            btnRegistrarMedico_->setText("Registrar médico");
            btnCancelarEdicionMed_->setVisible(false);
        };

        connect(btnCancelarEdicionMed_, &QPushButton::clicked, this, [limpiarMed]() { limpiarMed(); });

        connect(btnRegistrarMedico_, &QPushButton::clicked, this, [this, limpiarMed]() {
            try {
                const string cmp = inputMedCmp_->text().trimmed().toStdString();
                const string nom = inputMedNombre_->text().trimmed().toStdString();
                const string esp = comboMedEspecialidad_->currentText().trimmed().toStdString();
                if (medicoEditandoId_ > 0) {
                    servicio_.actualizarMedico(Medico{medicoEditandoId_, cmp, nom, esp});
                } else {
                    servicio_.registrarMedico(cmp, nom, esp);
                }
                limpiarMed();
            } catch (const exception& ex) {
                QMessageBox::warning(this, "Médicos", QString::fromStdString(ex.what()));
            }
        });
    }

    filtroMedicos_ = new QLineEdit(widget);
    filtroMedicos_->setPlaceholderText("Buscar médico por nombre, CMP o especialidad...");
    timerFiltroMedicos_ = new QTimer(this);
    timerFiltroMedicos_->setSingleShot(true);
    timerFiltroMedicos_->setInterval(75);
    connect(timerFiltroMedicos_, &QTimer::timeout, this, [this]() { refrescarTablaMedicos(); });
    connect(filtroMedicos_, &QLineEdit::textChanged, this, [this](const QString&) {
        timerFiltroMedicos_->start();
    });
    lay->addWidget(filtroMedicos_);

    auto* splitter = new QSplitter(Qt::Horizontal, widget);

    tablaMedicos_ = new QTableWidget(splitter);
    tablaMedicos_->setColumnCount(4);
    tablaMedicos_->setHorizontalHeaderLabels({"ID", "CMP", "Nombre", "Especialidad"});
    tablaMedicos_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tablaMedicos_->setSelectionMode(QAbstractItemView::SingleSelection);
    tablaMedicos_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaMedicos_->horizontalHeader()->setStretchLastSection(true);
    tablaMedicos_->verticalHeader()->setVisible(false);

    auto* panelConsMed = new QWidget(splitter);
    auto* layCM = new QVBoxLayout(panelConsMed);
    layCM->setContentsMargins(0, 0, 0, 0);
    layCM->setSpacing(6);
    labelTituloConsultasMed_ = new QLabel("Seleccione un médico para ver sus consultas asignadas.", panelConsMed);
    labelTituloConsultasMed_->setStyleSheet("color: #475569; font-weight: 600;");
    tablaConsultasMed_ = new QTableWidget(panelConsMed);
    tablaConsultasMed_->setColumnCount(5);
    tablaConsultasMed_->setHorizontalHeaderLabels({"Consulta", "Fecha", "Paciente", "Total S/", "Estado"});
    tablaConsultasMed_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaConsultasMed_->horizontalHeader()->setStretchLastSection(true);
    tablaConsultasMed_->verticalHeader()->setVisible(false);
    layCM->addWidget(labelTituloConsultasMed_);
    layCM->addWidget(tablaConsultasMed_, 1);

    connect(tablaMedicos_, &QTableWidget::itemSelectionChanged, this, [this]() {
        refrescarConsultasMedico();
    });

    splitter->addWidget(tablaMedicos_);
    splitter->addWidget(panelConsMed);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    lay->addWidget(splitter, 1);

    if (servicio_.esAdministrador()) {
        auto* accMed = new QHBoxLayout();
        btnEditarMedico_ = new QPushButton("Editar médico", widget);
        btnEditarMedico_->setObjectName("btnSecundario");
        btnEliminarMedico_ = new QPushButton("Eliminar médico", widget);
        btnEliminarMedico_->setObjectName("btnPeligro");
        accMed->addWidget(btnEditarMedico_);
        accMed->addStretch();
        accMed->addWidget(btnEliminarMedico_);
        lay->addLayout(accMed);

        connect(btnEditarMedico_, &QPushButton::clicked, this, [this]() {
            const int fila = tablaMedicos_->currentRow();
            if (fila < 0) {
                QMessageBox::information(this, "Editar médico", "Seleccione un médico de la tabla.");
                return;
            }
            const int mid = tablaMedicos_->item(fila, 0)->text().toInt();
            for (const auto& m : medicosCache_) {
                if (m.id == mid) {
                    medicoEditandoId_ = m.id;
                    inputMedCmp_->setText(QString::fromStdString(m.cmp));
                    inputMedNombre_->setText(QString::fromStdString(m.nombre));
                    comboMedEspecialidad_->setCurrentText(QString::fromStdString(m.especialidad));
                    btnRegistrarMedico_->setText("Guardar cambios");
                    btnCancelarEdicionMed_->setVisible(true);
                    validarFormularioMedico();
                    return;
                }
            }
        });

        connect(btnEliminarMedico_, &QPushButton::clicked, this, [this]() {
            const int fila = tablaMedicos_->currentRow();
            if (fila < 0) {
                QMessageBox::information(this, "Eliminar médico", "Seleccione un médico de la tabla.");
                return;
            }
            const int mid = tablaMedicos_->item(fila, 0)->text().toInt();
            const QString nom = tablaMedicos_->item(fila, 2)->text();
            const auto resp = QMessageBox::question(
                this, "Confirmar eliminación",
                QString("¿Desea eliminar al médico %1?").arg(nom));
            if (resp != QMessageBox::Yes) return;
            try {
                servicio_.eliminarMedico(mid);
            } catch (const exception& ex) {
                QMessageBox::warning(this, "No se puede eliminar", QString::fromStdString(ex.what()));
            }
        });

        validarFormularioMedico();
    }

    return widget;
}

QWidget* ClinicaWindow::crearPestanaCaja() {
    auto* widget = new QWidget(this);
    auto* lay = new QVBoxLayout(widget);
    lay->setSpacing(14);

    auto* cards = new QHBoxLayout();
    cards->addWidget(crearTarjetaMetrica("Total consultas", cardTotalConsultas_, widget));
    cards->addWidget(crearTarjetaMetrica("Programadas", cardProgramadas_, widget));
    cards->addWidget(crearTarjetaMetrica("Atendidas", cardAtendidas_, widget));
    cards->addWidget(crearTarjetaMetrica("Canceladas", cardCanceladas_, widget));
    cards->addWidget(crearTarjetaMetrica("Total facturado activo", cardTotalFacturado_, widget));
    lay->addLayout(cards);

    tablaDesgloseSeguro_ = new QTableWidget(widget);
    tablaDesgloseSeguro_->setColumnCount(2);
    tablaDesgloseSeguro_->setHorizontalHeaderLabels({"Tipo de seguro", "Total facturado S/"});
    tablaDesgloseSeguro_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaDesgloseSeguro_->horizontalHeader()->setStretchLastSection(true);
    tablaDesgloseSeguro_->verticalHeader()->setVisible(false);
    lay->addWidget(tablaDesgloseSeguro_, 1);

    auto* expRow = new QHBoxLayout();
    expRow->addStretch();
    btnExportarCsv_ = new QPushButton("Exportar CSV", widget);
    btnExportarHtml_ = new QPushButton("Exportar HTML", widget);
    btnExportarCsv_->setVisible(servicio_.esAdministrador());
    btnExportarHtml_->setVisible(servicio_.esAdministrador());
    expRow->addWidget(btnExportarCsv_);
    expRow->addWidget(btnExportarHtml_);
    lay->addLayout(expRow);

    connect(btnExportarCsv_, &QPushButton::clicked, this, [this]() {
        const QString ruta = QFileDialog::getSaveFileName(this, "Guardar CSV", "reporte_caja.csv", "CSV (*.csv)");
        if (ruta.isEmpty()) return;
        try {
            servicio_.exportarReporteCsv(ruta.toStdString());
            QMessageBox::information(this, "Exportacion", "Reporte CSV guardado correctamente.");
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Error", QString::fromStdString(ex.what()));
        }
    });

    connect(btnExportarHtml_, &QPushButton::clicked, this, [this]() {
        const QString ruta = QFileDialog::getSaveFileName(this, "Guardar HTML", "reporte_caja.html", "HTML (*.html)");
        if (ruta.isEmpty()) return;
        try {
            servicio_.exportarReporteHtml(ruta.toStdString());
            QMessageBox::information(this, "Exportacion", "Reporte HTML guardado correctamente.");
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Error", QString::fromStdString(ex.what()));
        }
    });

    return widget;
}

QWidget* ClinicaWindow::crearPestanaAdmin() {
    auto* widget = new QWidget(this);
    auto* lay = new QVBoxLayout(widget);

    auto* grpUser = new QGroupBox("Crear nuevo usuario", widget);
    auto* uRow = new QHBoxLayout(grpUser);
    uRow->setSpacing(10);

    auto crearCampoUser = [&](QWidget* editor, QLabel*& errOut, int stretch) {
        auto* col = new QVBoxLayout();
        col->setSpacing(3);
        col->setContentsMargins(0, 0, 0, 0);
        errOut = new QLabel("", grpUser);
        errOut->setObjectName("fieldError");
        errOut->setMinimumHeight(16);
        col->addWidget(editor);
        col->addWidget(errOut);
        uRow->addLayout(col, stretch);
    };

    inputUserNuevo_ = new QLineEdit(grpUser);
    inputUserNuevo_->setPlaceholderText("Nombre de usuario");
    inputUserNombre_ = new QLineEdit(grpUser);
    inputUserNombre_->setPlaceholderText("Nombre completo");
    inputUserPass_ = new QLineEdit(grpUser);
    inputUserPass_->setPlaceholderText("Contraseña, mín. 8 caracteres con números");
    inputUserPass_->setEchoMode(QLineEdit::Password);
    comboUserRol_ = new QComboBox(grpUser);
    comboUserRol_->addItem("Recepcionista", static_cast<int>(RolUsuario::Recepcionista));
    comboUserRol_->addItem("Administrador", static_cast<int>(RolUsuario::Administrador));

    crearCampoUser(inputUserNuevo_, errUserNuevo_, 1);
    crearCampoUser(inputUserNombre_, errUserNombre_, 2);
    crearCampoUser(inputUserPass_, errUserPass_, 1);

    auto* colRol = new QVBoxLayout();
    colRol->setSpacing(3);
    colRol->setContentsMargins(0, 0, 0, 0);
    auto* spRol = new QLabel("", grpUser);
    spRol->setMinimumHeight(16);
    colRol->addWidget(comboUserRol_);
    colRol->addWidget(spRol);
    uRow->addLayout(colRol, 1);

    auto* colBtnU = new QVBoxLayout();
    colBtnU->setSpacing(3);
    colBtnU->setContentsMargins(0, 0, 0, 0);
    btnCrearUser_ = new QPushButton("Crear usuario", grpUser);
    btnCrearUser_->setEnabled(false);
    auto* spBtnU = new QLabel("", grpUser);
    spBtnU->setMinimumHeight(16);
    colBtnU->addWidget(btnCrearUser_);
    colBtnU->addWidget(spBtnU);
    uRow->addLayout(colBtnU);
    lay->addWidget(grpUser);

    auto valUser = [this]() { validarFormularioUsuario(); };
    connect(inputUserNuevo_, &QLineEdit::textChanged, this, [valUser](const QString&) { valUser(); });
    connect(inputUserNombre_, &QLineEdit::textChanged, this, [valUser](const QString&) { valUser(); });
    connect(inputUserPass_, &QLineEdit::textChanged, this, [valUser](const QString&) { valUser(); });

    connect(btnCrearUser_, &QPushButton::clicked, this, [this]() {
        try {
            const auto rol = static_cast<RolUsuario>(comboUserRol_->currentData().toInt());
            servicio_.registrarUsuario(inputUserNuevo_->text().trimmed().toStdString(),
                                       inputUserNombre_->text().trimmed().toStdString(),
                                       inputUserPass_->text().toStdString(), rol);
            inputUserNuevo_->clear();
            inputUserNombre_->clear();
            inputUserPass_->clear();
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Usuario", QString::fromStdString(ex.what()));
        }
    });

    auto* splitter = new QSplitter(Qt::Horizontal, widget);

    auto* panelUsuarios = new QWidget(splitter);
    auto* layUsers = new QVBoxLayout(panelUsuarios);
    layUsers->setContentsMargins(0, 0, 0, 0);
    tablaUsuarios_ = new QTableWidget(panelUsuarios);
    tablaUsuarios_->setColumnCount(5);
    tablaUsuarios_->setHorizontalHeaderLabels({"ID", "Usuario", "Nombre", "Rol", "Estado"});
    tablaUsuarios_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tablaUsuarios_->setSelectionMode(QAbstractItemView::SingleSelection);
    tablaUsuarios_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaUsuarios_->horizontalHeader()->setStretchLastSection(true);
    tablaUsuarios_->verticalHeader()->setVisible(false);

    auto* accUser = new QHBoxLayout();
    accUser->addStretch();
    btnToggleEstadoUser_ = new QPushButton("Activar o desactivar", panelUsuarios);
    btnToggleEstadoUser_->setObjectName("btnSecundario");
    accUser->addWidget(btnToggleEstadoUser_);
    layUsers->addWidget(tablaUsuarios_, 1);
    layUsers->addLayout(accUser);

    connect(btnToggleEstadoUser_, &QPushButton::clicked, this, [this]() {
        const int fila = tablaUsuarios_->currentRow();
        if (fila < 0) {
            QMessageBox::information(this, "Usuarios", "Seleccione un usuario de la tabla.");
            return;
        }
        const int uid = tablaUsuarios_->item(fila, 0)->text().toInt();
        const bool estaActivo = (tablaUsuarios_->item(fila, 4)->text() == "Activo");
        try {
            servicio_.cambiarEstadoUsuario(uid, !estaActivo);
        } catch (const exception& ex) {
            QMessageBox::warning(this, "Usuarios", QString::fromStdString(ex.what()));
        }
    });

    tablaAuditoria_ = new QTableWidget(splitter);
    tablaAuditoria_->setColumnCount(4);
    tablaAuditoria_->setHorizontalHeaderLabels({"Fecha", "Usuario", "Acción", "Detalle"});
    tablaAuditoria_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tablaAuditoria_->horizontalHeader()->setStretchLastSection(true);
    tablaAuditoria_->verticalHeader()->setVisible(false);

    splitter->addWidget(panelUsuarios);
    splitter->addWidget(tablaAuditoria_);
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    lay->addWidget(splitter, 1);

    validarFormularioUsuario();
    return widget;
}

OpcionesTarifa ClinicaWindow::leerOpcionesTarifa() const {
    OpcionesTarifa op;
    op.seguro = static_cast<TipoSeguro>(comboSeguro_->currentData().toInt());
    op.descuentoAdultoMayor = chkAdultoMayor_->isChecked();
    op.recargoEmergencia = chkEmergencia_->isChecked();
    op.copagoLaboratorio = chkLaboratorio_->isChecked();
    return op;
}

void ClinicaWindow::actualizarVistaPreviaTarifa() {
    auto est = TarifaStrategyFactory::crear(leerOpcionesTarifa());
    const double total = est->calcular(spinTarifaBase_->value());
    labelTotalPreview_->setText(QString("Total estimado: S/ %1").arg(total, 0, 'f', 2));
}

int ClinicaWindow::idConsultaSeleccionada() const {
    const int fila = tablaConsultas_->currentRow();
    if (fila < 0) return 0;
    auto* item = tablaConsultas_->item(fila, 0);
    return item ? item->text().toInt() : 0;
}

void ClinicaWindow::refrescarTodo() {
    btnDeshacer_->setEnabled(servicio_.puedeDeshacer());
    consultasCache_ = servicio_.listarConsultas();
    pacientesCache_ = servicio_.listarPacientes();
    medicosCache_ = servicio_.listarMedicos();
    refrescarCombos();
    refrescarTablaConsultas();
    refrescarTablaPacientes();
    refrescarTablaMedicos();
    refrescarCaja();
    refrescarAdmin();
    actualizarVistaPreviaTarifa();
}

void ClinicaWindow::refrescarCombos() {
    const int pacPrev = comboPaciente_->currentData().toInt();
    comboPaciente_->clear();
    for (const auto& p : servicio_.listarPacientes()) {
        const string edadTxt = ValidadorDatos::formatearEdad(p.fechaNacimiento);
        comboPaciente_->addItem(QString::fromStdString(p.nombre + ", " + edadTxt), p.id);
    }
    const int idxP = comboPaciente_->findData(pacPrev);
    if (idxP >= 0) comboPaciente_->setCurrentIndex(idxP);

    const int medPrev = comboMedico_->currentData().toInt();
    comboMedico_->clear();
    QSet<QString> especialidades;
    for (const auto& m : servicio_.listarMedicos()) {
        comboMedico_->addItem(QString::fromStdString(m.nombre + " - " + m.especialidad), m.id);
        especialidades.insert(QString::fromStdString(m.especialidad));
    }
    const int idxM = comboMedico_->findData(medPrev);
    if (idxM >= 0) comboMedico_->setCurrentIndex(idxM);

    const QString espPrev = filtroEspecialidad_->currentText();
    filtroEspecialidad_->blockSignals(true);
    filtroEspecialidad_->clear();
    filtroEspecialidad_->addItem("Todas");
    for (const auto& e : especialidades) {
        filtroEspecialidad_->addItem(e);
    }
    const int idxE = filtroEspecialidad_->findText(espPrev);
    if (idxE >= 0) filtroEspecialidad_->setCurrentIndex(idxE);
    filtroEspecialidad_->blockSignals(false);
}

void ClinicaWindow::refrescarTablaConsultas() {
    const string texto = filtroTexto_->text().trimmed().toStdString();
    const string esp = filtroEspecialidad_->currentText().toStdString();
    const string seg = filtroSeguro_->currentText().toStdString();
    const QString estTxt = filtroEstado_->currentText();
    optional<EstadoConsulta> estFiltro;
    if (estTxt != "Todos") {
        estFiltro = textoAEstadoConsulta(estTxt.toStdString());
    }

    vector<const Consulta*> lista;
    lista.reserve(consultasCache_.size());
    for (const auto& c : consultasCache_) {
        if (!texto.empty() &&
            !ValidadorDatos::contieneNormalizado(c.pacienteNombre, texto) &&
            !ValidadorDatos::contieneNormalizado(c.pacienteDni, texto)) {
            continue;
        }
        if (!esp.empty() && esp != "Todas" && !ValidadorDatos::contieneNormalizado(c.especialidad, esp)) {
            continue;
        }
        if (!seg.empty() && seg != "Todos" && !ValidadorDatos::contieneNormalizado(c.aseguradora, seg)) {
            continue;
        }
        if (estFiltro.has_value() && c.estado != *estFiltro) {
            continue;
        }
        lista.push_back(&c);
    }

    tablaConsultas_->setUpdatesEnabled(false);
    tablaConsultas_->setRowCount(static_cast<int>(lista.size()));
    for (int i = 0; i < static_cast<int>(lista.size()); ++i) {
        const auto& c = *lista[i];
        const string fechaCorta = c.fechaHora.size() >= 16 ? c.fechaHora.substr(0, 16) : c.fechaHora;
        tablaConsultas_->setItem(i, 0, new QTableWidgetItem(QString::number(c.id)));
        tablaConsultas_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(fechaCorta)));
        tablaConsultas_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(c.pacienteNombre)));
        tablaConsultas_->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(c.especialidad)));
        tablaConsultas_->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(c.aseguradora)));
        tablaConsultas_->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(c.modificadores)));
        tablaConsultas_->setItem(i, 6, new QTableWidgetItem(QString::number(c.montoBase, 'f', 2)));
        tablaConsultas_->setItem(i, 7, new QTableWidgetItem(QString::number(c.montoFinal, 'f', 2)));

        auto* itemEst = new QTableWidgetItem(QString::fromStdString(estadoConsultaATexto(c.estado)));
        QFont fBold = itemEst->font();
        fBold.setBold(true);
        itemEst->setFont(fBold);
        if (c.estado == EstadoConsulta::Programada) {
            itemEst->setForeground(QBrush(QColor("#1d4ed8")));
        } else if (c.estado == EstadoConsulta::Atendida) {
            itemEst->setForeground(QBrush(QColor("#15803d")));
        } else {
            itemEst->setForeground(QBrush(QColor("#b91c1c")));
        }
        tablaConsultas_->setItem(i, 8, itemEst);
    }
    tablaConsultas_->setUpdatesEnabled(true);
}

void ClinicaWindow::refrescarTablaPacientes() {
    const string busqueda = filtroPacientes_ ? filtroPacientes_->text().trimmed().toStdString() : "";

    vector<const Paciente*> filtrados;
    filtrados.reserve(pacientesCache_.size());
    for (const auto& p : pacientesCache_) {
        if (!busqueda.empty() &&
            !ValidadorDatos::contieneNormalizado(p.nombre, busqueda) &&
            !ValidadorDatos::contieneNormalizado(p.dni, busqueda)) {
            continue;
        }
        filtrados.push_back(&p);
    }

    tablaPacientes_->setUpdatesEnabled(false);
    tablaPacientes_->setRowCount(static_cast<int>(filtrados.size()));
    for (int i = 0; i < static_cast<int>(filtrados.size()); ++i) {
        const auto& p = *filtrados[i];
        tablaPacientes_->setItem(i, 0, new QTableWidgetItem(QString::number(p.id)));
        tablaPacientes_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(p.dni)));
        tablaPacientes_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(p.nombre)));
        tablaPacientes_->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(p.fechaNacimiento)));
        tablaPacientes_->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(ValidadorDatos::formatearEdad(p.fechaNacimiento))));
        tablaPacientes_->setItem(i, 5, new QTableWidgetItem(QString::fromStdString(p.telefono)));
        tablaPacientes_->setItem(i, 6, new QTableWidgetItem(QString::fromStdString(p.correo)));
    }
    tablaPacientes_->setUpdatesEnabled(true);
    refrescarHistorialPaciente();
    validarFormularioPaciente();
}

void ClinicaWindow::validarFormularioPaciente() {
    if (!inputPacDni_ || !btnRegistrarPaciente_) return;

    bool todoOk = true;
    const string dni = inputPacDni_->text().trimmed().toStdString();
    const string nombre = inputPacNombre_->text().trimmed().toStdString();
    const string fecha = inputPacFechaNac_->date().toString("yyyy-MM-dd").toStdString();
    const string tel = inputPacTel_->text().trimmed().toStdString();
    const string correo = inputPacCorreo_->text().trimmed().toStdString();

    if (dni.empty()) {
        errPacDni_->setText("Obligatorio, 8 dígitos");
        todoOk = false;
    } else if (!ValidadorDatos::esDniValido(dni)) {
        const int faltan = 8 - static_cast<int>(dni.size());
        errPacDni_->setText(QString("Faltan %1 dígito%2").arg(faltan).arg(faltan == 1 ? "" : "s"));
        todoOk = false;
    } else {
        bool duplicado = false;
        for (const auto& p : pacientesCache_) {
            if (p.dni == dni && p.id != pacienteEditandoId_) {
                duplicado = true;
                break;
            }
        }
        if (duplicado) {
            errPacDni_->setText("DNI ya registrado");
            todoOk = false;
        } else {
            errPacDni_->setText("");
        }
    }

    if (nombre.empty()) {
        errPacNombre_->setText("Ingrese el nombre completo");
        todoOk = false;
    } else {
        errPacNombre_->setText("");
    }

    if (!ValidadorDatos::esFechaNacimientoValida(fecha)) {
        errPacFecha_->setText("Fecha no válida");
        todoOk = false;
    } else {
        errPacFecha_->setText("");
    }

    if (!tel.empty() && !ValidadorDatos::esTelefonoValido(tel)) {
        errPacTel_->setText("Teléfono inválido, ej. +51 987654321");
        todoOk = false;
    } else {
        errPacTel_->setText("");
    }

    if (!correo.empty() && !ValidadorDatos::esCorreoValido(correo)) {
        errPacCorreo_->setText("Correo inválido, ej. nombre@dominio.com");
        todoOk = false;
    } else {
        errPacCorreo_->setText("");
    }

    btnRegistrarPaciente_->setEnabled(todoOk);
}

void ClinicaWindow::validarFormularioUsuario() {
    if (!inputUserNuevo_ || !btnCrearUser_) return;
    bool ok = true;
    const string user = inputUserNuevo_->text().trimmed().toStdString();
    const QString nom = inputUserNombre_->text().trimmed();
    const string pass = inputUserPass_->text().toStdString();

    if (!ValidadorDatos::esUsernameValido(user)) {
        errUserNuevo_->setText("3 a 32 caracteres sin espacios");
        ok = false;
    } else {
        errUserNuevo_->setText("");
    }
    if (nom.isEmpty()) {
        errUserNombre_->setText("Ingrese el nombre completo");
        ok = false;
    } else {
        errUserNombre_->setText("");
    }
    if (!ValidadorDatos::esPasswordFuerte(pass)) {
        errUserPass_->setText("Mín. 8 caracteres, letras y números");
        ok = false;
    } else {
        errUserPass_->setText("");
    }
    btnCrearUser_->setEnabled(ok);
}

void ClinicaWindow::refrescarHistorialPaciente() {
    const int fila = tablaPacientes_->currentRow();
    if (fila < 0) {
        tablaHistorialPac_->setRowCount(0);
        if (labelTituloHistorial_) {
            labelTituloHistorial_->setText("Seleccione un paciente para ver su historial de consultas.");
        }
        return;
    }
    const int pid = tablaPacientes_->item(fila, 0)->text().toInt();
    const QString nombre = tablaPacientes_->item(fila, 2)->text();
    const auto hist = servicio_.historialPaciente(pid);
    if (labelTituloHistorial_) {
        if (hist.empty()) {
            labelTituloHistorial_->setText(QString("Historial de %1: sin consultas registradas.").arg(nombre));
        } else {
            labelTituloHistorial_->setText(QString("Historial de %1: %2 consulta%3.")
                                               .arg(nombre)
                                               .arg(hist.size())
                                               .arg(hist.size() == 1 ? "" : "s"));
        }
    }
    tablaHistorialPac_->setRowCount(static_cast<int>(hist.size()));
    for (int i = 0; i < static_cast<int>(hist.size()); ++i) {
        const auto& c = hist[i];
        const string fechaCorta = c.fechaHora.size() >= 16 ? c.fechaHora.substr(0, 16) : c.fechaHora;
        tablaHistorialPac_->setItem(i, 0, new QTableWidgetItem(QString("#%1").arg(c.id)));
        tablaHistorialPac_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(fechaCorta)));
        tablaHistorialPac_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(c.especialidad)));
        tablaHistorialPac_->setItem(i, 3, new QTableWidgetItem(QString::number(c.montoFinal, 'f', 2)));
        tablaHistorialPac_->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(estadoConsultaATexto(c.estado))));
    }
    tablaHistorialPac_->resizeColumnsToContents();
}

void ClinicaWindow::refrescarTablaMedicos() {
    if (!tablaMedicos_) return;
    const string busq = filtroMedicos_ ? filtroMedicos_->text().trimmed().toStdString() : "";

    vector<const Medico*> filtrados;
    filtrados.reserve(medicosCache_.size());
    for (const auto& m : medicosCache_) {
        if (!busq.empty() &&
            !ValidadorDatos::contieneNormalizado(m.nombre, busq) &&
            !ValidadorDatos::contieneNormalizado(m.cmp, busq) &&
            !ValidadorDatos::contieneNormalizado(m.especialidad, busq)) {
            continue;
        }
        filtrados.push_back(&m);
    }

    tablaMedicos_->setUpdatesEnabled(false);
    tablaMedicos_->setRowCount(static_cast<int>(filtrados.size()));
    for (int i = 0; i < static_cast<int>(filtrados.size()); ++i) {
        const auto& m = *filtrados[i];
        tablaMedicos_->setItem(i, 0, new QTableWidgetItem(QString::number(m.id)));
        tablaMedicos_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(m.cmp)));
        tablaMedicos_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(m.nombre)));
        tablaMedicos_->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(m.especialidad)));
    }
    tablaMedicos_->setUpdatesEnabled(true);
    refrescarConsultasMedico();
    validarFormularioMedico();
}

void ClinicaWindow::refrescarConsultasMedico() {
    if (!tablaMedicos_ || !tablaConsultasMed_) return;
    const int fila = tablaMedicos_->currentRow();
    if (fila < 0) {
        tablaConsultasMed_->setRowCount(0);
        if (labelTituloConsultasMed_) {
            labelTituloConsultasMed_->setText("Seleccione un médico para ver sus consultas asignadas.");
        }
        return;
    }
    const int mid = tablaMedicos_->item(fila, 0)->text().toInt();
    const QString nom = tablaMedicos_->item(fila, 2)->text();
    const auto lista = servicio_.consultasPorMedico(mid);
    if (labelTituloConsultasMed_) {
        if (lista.empty()) {
            labelTituloConsultasMed_->setText(QString("Consultas de %1: sin consultas asignadas.").arg(nom));
        } else {
            labelTituloConsultasMed_->setText(QString("Consultas de %1: %2 consulta%3.")
                                                  .arg(nom)
                                                  .arg(lista.size())
                                                  .arg(lista.size() == 1 ? "" : "s"));
        }
    }
    tablaConsultasMed_->setRowCount(static_cast<int>(lista.size()));
    for (int i = 0; i < static_cast<int>(lista.size()); ++i) {
        const auto& c = lista[i];
        const string fechaCorta = c.fechaHora.size() >= 16 ? c.fechaHora.substr(0, 16) : c.fechaHora;
        tablaConsultasMed_->setItem(i, 0, new QTableWidgetItem(QString("#%1").arg(c.id)));
        tablaConsultasMed_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(fechaCorta)));
        tablaConsultasMed_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(c.pacienteNombre)));
        tablaConsultasMed_->setItem(i, 3, new QTableWidgetItem(QString::number(c.montoFinal, 'f', 2)));
        tablaConsultasMed_->setItem(i, 4, new QTableWidgetItem(QString::fromStdString(estadoConsultaATexto(c.estado))));
    }
    tablaConsultasMed_->resizeColumnsToContents();
}

void ClinicaWindow::validarFormularioMedico() {
    if (!inputMedCmp_ || !btnRegistrarMedico_) return;
    bool ok = true;
    const string cmp = inputMedCmp_->text().trimmed().toStdString();
    const string nom = inputMedNombre_->text().trimmed().toStdString();
    const string esp = comboMedEspecialidad_->currentText().trimmed().toStdString();

    if (!ValidadorDatos::esCmpValido(cmp)) {
        errMedCmp_->setText("Formato válido: CMP-78450");
        ok = false;
    } else {
        bool dup = false;
        for (const auto& m : medicosCache_) {
            if (m.cmp == cmp && m.id != medicoEditandoId_) {
                dup = true;
                break;
            }
        }
        if (dup) {
            errMedCmp_->setText("CMP ya registrado");
            ok = false;
        } else {
            errMedCmp_->setText("");
        }
    }

    if (nom.empty()) {
        errMedNombre_->setText("Ingrese el nombre completo");
        ok = false;
    } else {
        errMedNombre_->setText("");
    }

    if (esp.empty()) {
        errMedEsp_->setText("Seleccione o escriba especialidad");
        ok = false;
    } else {
        errMedEsp_->setText("");
    }

    btnRegistrarMedico_->setEnabled(ok);
}

void ClinicaWindow::refrescarCaja() {
    const auto r = servicio_.obtenerResumenCaja();
    cardTotalConsultas_->setText(QString::number(r.totalConsultas));
    cardProgramadas_->setText(QString::number(r.programadas));
    cardAtendidas_->setText(QString::number(r.atendidas));
    cardCanceladas_->setText(QString::number(r.canceladas));
    cardTotalFacturado_->setText(QString("S/ %1").arg(r.totalFacturado, 0, 'f', 2));

    tablaDesgloseSeguro_->setRowCount(static_cast<int>(r.montoPorSeguro.size()));
    int row = 0;
    for (const auto& [seguro, monto] : r.montoPorSeguro) {
        tablaDesgloseSeguro_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(seguro)));
        tablaDesgloseSeguro_->setItem(row, 1, new QTableWidgetItem(QString("S/ %1").arg(monto, 0, 'f', 2)));
        ++row;
    }
    tablaDesgloseSeguro_->resizeColumnsToContents();
}

void ClinicaWindow::refrescarAdmin() {
    if (!servicio_.esAdministrador() || !tablaUsuarios_ || !tablaAuditoria_) {
        return;
    }
    const auto usuarios = servicio_.listarUsuarios();
    tablaUsuarios_->setRowCount(static_cast<int>(usuarios.size()));
    for (int i = 0; i < static_cast<int>(usuarios.size()); ++i) {
        const auto& u = usuarios[i];
        tablaUsuarios_->setItem(i, 0, new QTableWidgetItem(QString::number(u.id)));
        tablaUsuarios_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(u.username)));
        tablaUsuarios_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(u.nombreCompleto)));
        tablaUsuarios_->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(rolATexto(u.rol))));
        auto* estU = new QTableWidgetItem(u.activo ? "Activo" : "Inactivo");
        estU->setForeground(QBrush(QColor(u.activo ? "#15803d" : "#b91c1c")));
        tablaUsuarios_->setItem(i, 4, estU);
    }
    tablaUsuarios_->resizeColumnsToContents();

    const auto aud = servicio_.listarAuditoria();
    tablaAuditoria_->setRowCount(static_cast<int>(aud.size()));
    for (int i = 0; i < static_cast<int>(aud.size()); ++i) {
        const auto& a = aud[i];
        tablaAuditoria_->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(a.fechaHora)));
        tablaAuditoria_->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(a.usuario)));
        tablaAuditoria_->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(a.accion)));
        tablaAuditoria_->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(a.detalle)));
    }
    tablaAuditoria_->resizeColumnsToContents();
}
