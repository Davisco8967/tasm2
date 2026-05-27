#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <fstream>

// Includiamo le API di Windows per i dialoghi nativi
#include <windows.h>
#include <commdlg.h>

// Stream di classe per leggere (ifstream) e scrivere (ofstream) i file .asm
std::ifstream input_file;
std::ofstream output_file;

// Funzione ausiliaria per APRIRE un file esistente
void ApriFileBrowser() {
    char file_name[260] = { 0 };
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = file_name;
    ofn.nMaxFile = sizeof(file_name);
    ofn.lpstrFilter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "asm";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) == TRUE) {
        printf("File selezionato da aprire: %s\n", ofn.lpstrFile);
        if (input_file.is_open()) input_file.close();
        input_file.open(ofn.lpstrFile);
        // Qui inserirai la logica per leggere il file tramite input_file
    }
}

// Funzione ausiliaria per CREARE un nuovo file (o Salva Con Nome)
void SalvaFileBrowser() {
    char file_name[260] = { 0 };
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = file_name;
    ofn.nMaxFile = sizeof(file_name);
    ofn.lpstrFilter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "asm";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetSaveFileNameA(&ofn) == TRUE) {
        printf("Percorso per il nuovo file: %s\n", ofn.lpstrFile);
        if (output_file.is_open()) output_file.close();
        output_file.open(ofn.lpstrFile);
        // Qui inserirai la logica per scrivere il file tramite output_file
    }
}

int main() {
    if (!glfwInit()) return 1;

    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "TASM2 IDE", nullptr, nullptr);
    if (window == nullptr) return 1;
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // ---------------------------------------------------------
        // CREAZIONE DELLA BARRA DEI MENU IN ALTO
        // ---------------------------------------------------------
        if (ImGui::BeginMainMenuBar()) 
        {
            // TAB 1: FILE
            if (ImGui::BeginMenu("File")) 
            {
                // Opzione: Create new file
                if (ImGui::MenuItem("Create new file")) {
                    SalvaFileBrowser();
                }

                // Opzione: Open new file
                if (ImGui::MenuItem("Open new file")) {
                    ApriFileBrowser();
                }

                ImGui::EndMenu(); // Chiude il menu "File"
            }

            ImGui::EndMainMenuBar(); // Chiude la barra principale
        }

        // ---------------------------------------------------------
        // RENDERIZZAZIONE
        // ---------------------------------------------------------
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.15f, 0.16f, 0.21f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}