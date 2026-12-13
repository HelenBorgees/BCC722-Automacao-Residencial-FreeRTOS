#pragma once
// Copie para credenciais.h e preencha apenas na sua máquina.
constexpr char REDE_NOME[] = "";
constexpr char REDE_SENHA[] = "";
constexpr char IHM_USUARIO[] = "";
constexpr char IHM_SENHA[] = "";
static_assert(sizeof(REDE_NOME)>1 && sizeof(REDE_NOME)<=33, "Defina o nome da rede");
static_assert(sizeof(REDE_SENHA)>=9 && sizeof(REDE_SENHA)<=64, "Use de 8 a 63 caracteres ASCII na senha da rede");
static_assert(sizeof(IHM_USUARIO)>1 && sizeof(IHM_SENHA)>1, "Configure o acesso local da IHM");
