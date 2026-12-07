#pragma once

#include "observer/IClinicaObserver.hpp"
#include "proxy/ClinicaControllerProxy.hpp"

#include <QMainWindow>

using namespace std;

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTabWidget;
class QTimer;

class ClinicaWindow final : public QMainWindow, public IClinicaObserver {
public:
    explicit ClinicaWindow(ClinicaControllerProxy& servicio, QWidget* parent = nullptr);
    ~ClinicaWindow() override;

    void alCambiarClinica(const EventoClinica& evento) override;
    bool solicitoCerrarSesion() const noexcept { return cerrarSesionSolicitado_; }

private:
    QWidget* crearPestanaConsultas();
    QWidget* crearPestanaPacientes();
    QWidget* crearPestanaMedicos();
    QWidget* crearPestanaCaja();
    QWidget* crearPestanaAdmin();

    void refrescarTodo();
    void refrescarCombos();
    void refrescarTablaConsultas();
    void refrescarTablaPacientes();
    void refrescarHistorialPaciente();
    void refrescarTablaMedicos();
    void refrescarConsultasMedico();
    void validarFormularioPaciente();
    void validarFormularioMedico();
    void validarFormularioUsuario();
    void refrescarCaja();
    void refrescarAdmin();
    void actualizarVistaPreviaTarifa();
    OpcionesTarifa leerOpcionesTarifa() const;
    int idConsultaSeleccionada() const;

    ClinicaControllerProxy& servicio_;
    int consultaEditandoId_ = 0;
    int pacienteEditandoId_ = 0;
    int medicoEditandoId_ = 0;
    bool cerrarSesionSolicitado_ = false;

    QTabWidget* tabs_ = nullptr;
    QLabel* labelEstadoBarra_ = nullptr;
    QPushButton* btnDeshacer_ = nullptr;
    QPushButton* btnCerrarSesion_ = nullptr;

    // Pestana Consultas
    QComboBox* comboPaciente_ = nullptr;
    QComboBox* comboMedico_ = nullptr;
    QDoubleSpinBox* spinTarifaBase_ = nullptr;
    QComboBox* comboSeguro_ = nullptr;
    QCheckBox* chkAdultoMayor_ = nullptr;
    QCheckBox* chkEmergencia_ = nullptr;
    QCheckBox* chkLaboratorio_ = nullptr;
    QLineEdit* inputObs_ = nullptr;
    QLabel* labelTotalPreview_ = nullptr;
    QPushButton* btnGuardarConsulta_ = nullptr;
    QPushButton* btnCancelarEdicion_ = nullptr;

    QLineEdit* filtroTexto_ = nullptr;
    QComboBox* filtroEspecialidad_ = nullptr;
    QComboBox* filtroSeguro_ = nullptr;
    QComboBox* filtroEstado_ = nullptr;
    QTableWidget* tablaConsultas_ = nullptr;
    QPushButton* btnEditar_ = nullptr;
    QPushButton* btnAtender_ = nullptr;
    QPushButton* btnCancelarCita_ = nullptr;
    QPushButton* btnEliminar_ = nullptr;
    QTimer* timerFiltroConsultas_ = nullptr;
    QTimer* timerFiltroPacientes_ = nullptr;
    QTimer* timerFiltroMedicos_ = nullptr;
    vector<Consulta> consultasCache_;

    // Pestana Pacientes
    QLineEdit* inputPacDni_ = nullptr;
    QLineEdit* inputPacNombre_ = nullptr;
    QDateEdit* inputPacFechaNac_ = nullptr;
    QLineEdit* inputPacTel_ = nullptr;
    QLineEdit* inputPacCorreo_ = nullptr;
    QLabel* errPacDni_ = nullptr;
    QLabel* errPacNombre_ = nullptr;
    QLabel* errPacFecha_ = nullptr;
    QLabel* errPacTel_ = nullptr;
    QLabel* errPacCorreo_ = nullptr;
    QPushButton* btnRegistrarPaciente_ = nullptr;
    QPushButton* btnCancelarEdicionPac_ = nullptr;
    QPushButton* btnEditarPaciente_ = nullptr;
    QPushButton* btnEliminarPaciente_ = nullptr;
    QLineEdit* filtroPacientes_ = nullptr;
    QLabel* labelTituloHistorial_ = nullptr;
    QTableWidget* tablaPacientes_ = nullptr;
    QTableWidget* tablaHistorialPac_ = nullptr;
    vector<Paciente> pacientesCache_;

    // Pestana Medicos
    QLineEdit* inputMedCmp_ = nullptr;
    QLineEdit* inputMedNombre_ = nullptr;
    QComboBox* comboMedEspecialidad_ = nullptr;
    QLabel* errMedCmp_ = nullptr;
    QLabel* errMedNombre_ = nullptr;
    QLabel* errMedEsp_ = nullptr;
    QPushButton* btnRegistrarMedico_ = nullptr;
    QPushButton* btnCancelarEdicionMed_ = nullptr;
    QPushButton* btnEditarMedico_ = nullptr;
    QPushButton* btnEliminarMedico_ = nullptr;
    QLineEdit* filtroMedicos_ = nullptr;
    QLabel* labelTituloConsultasMed_ = nullptr;
    QTableWidget* tablaMedicos_ = nullptr;
    QTableWidget* tablaConsultasMed_ = nullptr;
    vector<Medico> medicosCache_;

    // Pestana Caja y Reportes
    QLabel* cardTotalConsultas_ = nullptr;
    QLabel* cardProgramadas_ = nullptr;
    QLabel* cardAtendidas_ = nullptr;
    QLabel* cardCanceladas_ = nullptr;
    QLabel* cardTotalFacturado_ = nullptr;
    QTableWidget* tablaDesgloseSeguro_ = nullptr;
    QPushButton* btnExportarCsv_ = nullptr;
    QPushButton* btnExportarHtml_ = nullptr;

    // Pestana Admin (Auditoria y Usuarios)
    QTableWidget* tablaAuditoria_ = nullptr;
    QTableWidget* tablaUsuarios_ = nullptr;
    QLineEdit* inputUserNuevo_ = nullptr;
    QLineEdit* inputUserNombre_ = nullptr;
    QLineEdit* inputUserPass_ = nullptr;
    QComboBox* comboUserRol_ = nullptr;
    QLabel* errUserNuevo_ = nullptr;
    QLabel* errUserNombre_ = nullptr;
    QLabel* errUserPass_ = nullptr;
    QPushButton* btnCrearUser_ = nullptr;
    QPushButton* btnToggleEstadoUser_ = nullptr;
};
