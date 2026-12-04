#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>

/*CONSTANTES*/
#define PATH_MAX 4096
#define MAX_JOBS 64
#define MAX_CMDS 25
/*ESTRUCTURA JOBS*/
typedef struct{
    int activo; /*1 ACTIVO, 0 NO ACTIVO*/
    char comando[1024];
    pid_t pids[MAX_CMDS];
    int n_pids;
    int numero_job;
    char estado[64];
}tjobs;
/*FUNCIONES*/
void manejador(int sig){
    (void)sig;
    write(STDOUT_FILENO, "\n", 1); /*MAS SEGURO QUE printf EN MANEJADORES*/
}
void mostrar_job(int numero_job, char *estado, char *command,int jobs_c, int i){
    const char *sufijo;
    if(strcmp(estado,"Running")==0){
        sufijo="&";
    }
    else{
        sufijo="";
    }
    if (i == jobs_c - 1) {/*ULTIMO JOB*/
        printf("[%d]+ %s %s%s\n", numero_job, estado,command,sufijo);
        }
    else if (i == jobs_c - 2) {/*PENULTIMO JOB*/
        printf("[%d]- %s %s%s\n", numero_job, estado,command,sufijo);
        }
    else {/*RESTO JOBS*/
        printf("[%d] %s %s%s\n", numero_job, estado,command,sufijo);
        }
    }
void anadir_job(int jobs_c,tjobs *jobs ,int max, char *buf, int c_hijos, char *estado,pid_t *pids_hijos){
    int i;
    int len;
    jobs[jobs_c].numero_job=max+1;
    for(i=0;i<c_hijos;i++){
        jobs[jobs_c].pids[i]=pids_hijos[i];

        }
    jobs[jobs_c].n_pids=c_hijos;
    jobs[jobs_c].activo=1;
    strcpy(jobs[jobs_c].comando, buf);    
    len = strlen(jobs[jobs_c].comando);
    while (len > 0 && (jobs[jobs_c].comando[len - 1] == '&' || 
        jobs[jobs_c].comando[len - 1] == ' ' || 
        jobs[jobs_c].comando[len - 1] == '\t')) {
            jobs[jobs_c].comando[len - 1] = '\0';
            len--;
        }
    if(strcmp(estado,"s")==0){
        strcpy(jobs[jobs_c].estado,"Stopped");
    printf("\n[%d]+  Stopped                 %s\n",jobs[jobs_c].numero_job, jobs[jobs_c].comando);
        } 
    else if(strcmp(estado,"r")==0){
        strcpy(jobs[jobs_c].estado,"Running");
        printf("[%d]\n",jobs[jobs_c].pids[jobs[jobs_c].n_pids-1]);
        }
    }
int buscar_maximo(int jobs_c, tjobs *jobs){
    int max=0;
    int i;
    for(i=0;i<jobs_c;i++){
        if(jobs[i].numero_job > max){
            max=jobs[i].numero_job;
            }
        }
    return max;
    }   
/*MAIN*/
int main(void) {
    /*VARIABLES*/
    char buf[1024];
    char ruta[PATH_MAX];
    tline *line;
    int *pipes;
    pid_t *pids_hijos;
    int c_hijos;
    int i,j,k,x,c;
    int hay_error;
    int fd_redir;
    char *destino;
    tjobs jobs[MAX_JOBS]={0};
    pid_t pid_devuelto;
    int status;
    int jobs_c=0;
    int max;
    int n_bg;
    int error;
    int quedan_vivos;
    int encontrado;
    mode_t mascara_actual;
    long valor;
    char *endptr;
    int salto;
    struct sigaction sa;
    
    /*INICIALIZAR JOBS*/
    for(i=0;i<MAX_JOBS;i++){
        jobs[i].activo=0;
       
    }
    /*SIGNAL*/
    /*BACKGROUND & PADRE = IGNORAR SIGNALS*/
    /*MANEJADOR PARA QUE SALTE DE LINEA AL PULSAR CTRL + C*/
    sa.sa_handler = manejador;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL); /*PARA QUE fgets SE INTERRUMPA Y MUESTRE NUEVO PROMT*/
    signal(SIGTSTP,SIG_IGN);
    signal(SIGTTOU,SIG_IGN);/*EVITA MINISHELL PARE TRAS RECUPERAR TERMINAL*/
    signal(SIGTTIN,SIG_IGN);
    /*LOOP PRINCIPAL*/
    while(1){
            /*LOOP LIMPIEZA HIJOS ZOMBIES*/
            /*JOB BORRA CUANDO MUEREN TODOS SUS PIDS*/
            while ((pid_devuelto = waitpid(-1, NULL, WNOHANG)) > 0) {
                for (i = 0; i < jobs_c; i++) {
                    encontrado = 0;

                    for (j = 0; j < jobs[i].n_pids; j++) {/*LOOP ENCONTRAR PID*/
                        if (jobs[i].pids[j] == pid_devuelto) {
                            jobs[i].pids[j] = 0;
                            encontrado = 1;
                            break;
                            }
                        }
                    if (encontrado) {
                        quedan_vivos = 0; /*VERIFICA TODOS PIDS DEL MANDATO MUERTOS*/
                        for (j = 0; j < jobs[i].n_pids; j++) {
                            if (jobs[i].pids[j] != 0) {
                                quedan_vivos = 1;
                                break;
                                }
                            }
                    if (!quedan_vivos) {/*SI TODOS PIDS MANDATOS MUERTOS*/

                        mostrar_job(jobs[i].numero_job,"Done",jobs[i].comando,jobs_c,i);
                        for (x = i; x < jobs_c - 1; x++) {/*DESPLAZA RESTO JOBS*/
                            jobs[x] = jobs[x + 1];
                            }
                        jobs[jobs_c - 1].activo = 0;
                        jobs_c--;
                        }
                    break;
                        }
                    }
                }   
            /*PROMPT*/
           printf("msh> ");
           fflush(stdout);
           errno=0;
           /*LEER TECLADO*/
           if( fgets(buf,sizeof(buf),stdin)==NULL){
            if(errno==EINTR){
                clearerr(stdin);
                continue;
                }
            else{
                break;
                }
                }
            if (strchr(buf, '\n') == NULL && strlen(buf) == sizeof(buf) - 1) {
                fprintf(stderr, "Error: línea demasiado larga\n");
                c = getchar();
                while( c != '\n' && c != EOF){
                    c = getchar();
                   
                    } 
                continue;
                }
            buf[strcspn(buf, "\n")] = '\0';
            /*USAR parser.h*/
            line = tokenize(buf);
            if (line == NULL) {
                continue;
                }

            /*NO COMANDOS*/
            if(line->ncommands == 0) {
                continue;
                }

            /*UN COMANDO*/
            if(line->ncommands == 1){
            /*COMANDOS INTERNOS*/
                /*EXIT*/
                if(strcmp("exit",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc>1){
                        fprintf(stderr,"%s: Error, demasiados argumentos para comando\n",line->commands[0].argv[0]);
                        continue;
                        }
                    else{
                        break;
                        }
                    }
                /*CD*/
                else if(strcmp("cd",line->commands[0].argv[0])==0){
                    /*NO ARGS= \HOME*/
                    if(line->commands[0].argc == 1){
                        destino=getenv("HOME");
                        if(destino ==NULL){
                            fprintf(stderr,"Error a la hora de hacer getenv(`Home`)\n");
                            continue;
                            }
                        else{
                           if( chdir(destino)!=0){
                                perror("cd");
                                continue;
                                }
                           if(getcwd(ruta,sizeof(ruta))==NULL){
                                perror("getcwd");
                                continue;
                                }
                            
                            }
                        printf("%s\n",ruta);
                        }
                    /*UN ARG = RUTA*/
                    else if(line->commands[0].argc == 2){
                        
                        destino=line->commands[0].argv[1];
                        if( chdir(destino)!=0){
                                perror("cd");
                                continue;
                           }
                        if(getcwd(ruta,sizeof(ruta))==NULL){
                                perror("getcwd");
                                continue;
                           }
                        printf("%s\n",ruta);

                        }
                    /*>1 ARG = MENSAJE ERROR*/
                    else{
                        fprintf(stderr,"Error: Demasiados argumentos\n");
                        }
                    
                    continue;
                    }
                /*BG*/
                else if(strcmp("bg",line->commands[0].argv[0])==0){
                    /*NO ARGS = PRIMERO PARADO*/
                    if(line->commands[0].argc==1){
                        for(i=jobs_c-1;i>=0;i--){/*BUSQUEDA PRIMER JOB PARADO*/
                            if(strcmp("Stopped",jobs[i].estado)==0){
                                for(j=0;j<jobs[i].n_pids;j++){
                                    if(jobs[i].pids[j]!=0){
                                        if(kill(jobs[i].pids[j],SIGCONT)==-1){/*SENAL CAMBIA DE STOPPED A RUNNING EN BACKGROUND*/
                                            perror("kill"); 
                                            }
                                        }
                                    }
                                /*CAMBIA JOB estado*/
                                strcpy(jobs[i].estado,"Running");
                                /*MUESTRA MENSAJE*/
                                mostrar_job(jobs[i].numero_job,jobs[i].estado,jobs[i].comando,jobs_c,i);
                                break;
                                }
                            }
                        continue;
                        }
                    /*1 ARG = JOB PASADO*/
                    else if(line->commands[0].argc==2){
                        n_bg=atoi(line->commands[0].argv[1]); /*CAMBIAR ARG A INT*/
                        error=1;
                        for(i=jobs_c-1;i>=0;i--){
                            if(strcmp("Stopped",jobs[i].estado)==0 && jobs[i].numero_job==n_bg){/*BUSCAR JOB PEDIDO */
                                error=0;
                                for(j=0;j<jobs[i].n_pids;j++){
                                    if(jobs[i].pids[j]!=0){
                                        if(kill(jobs[i].pids[j],SIGCONT)==-1){/*SENAL PASA DE STOPPED A RUNNING EN BACKGROUND*/
                                            perror("kill");
                                            }
                                        }
                                    }
                                /*CAMBIAR JOB estado*/
                                strcpy(jobs[i].estado,"Running");
                                /*MOSTRAR MENSAJE*/
                                mostrar_job(jobs[i].numero_job,jobs[i].estado,jobs[i].comando,jobs_c,i);
                                break;
                                }
                            else if(strcmp("Running",jobs[i].estado)==0 && jobs[i].numero_job==n_bg){/*JOB ESTA RUNNING = IGNORAR*/
                                error=0;
                                break;
                                }
                            }
                        /*JOB NO ENCONTRADO*/
                        if(error==1){
                            fprintf(stderr,"Error: Numero de job %d no encontrado\n",n_bg);
                            }
                        }
                    /*>1 ARGS =  MENSAJE DE ERROR*/
                    else{
                        fprintf(stderr,"Error: Demasiados argumentos\n");
                        }
                    continue;
                    }
                /*JOBS*/
                else if(strcmp("jobs",line->commands[0].argv[0])==0){
                    /*>1 ARGS = MENSAJE DE ERROR*/
                    if(line->commands[0].argc>1){
                        fprintf(stderr,"Error: el mandato jobs no acepta argumentos\n");
                        continue;
                        }
                    /*MOSTRAR JOBS*/
                    for(i=0;i<jobs_c;i++){
                            mostrar_job(jobs[i].numero_job,jobs[i].estado,jobs[i].comando,jobs_c,i);
                        }
                    continue;
                    }
                /*UMASK*/
                else if(strcmp("umask",line->commands[0].argv[0])==0){
                    /*NO ARGS = MOSTRAR MASCARA ACTUAL*/
                    if(line->commands[0].argc==1){
                        mascara_actual=umask(0);
                        umask(mascara_actual);
                        printf("%04o\n", mascara_actual);
                        }
                    /* 1 ARG = CAMBIAR MASCARA*/
                    else if (line->commands[0].argc == 2) {
                        valor = strtol(line->commands[0].argv[1], &endptr, 8); /*CAMBIAR STRING A OCTAL*/
                        if (line->commands[0].argv[1][0] == '\0' || *endptr != '\0') {
                            fprintf(stderr, "Error: Valor no válido\n");
                            }
                        else if (valor >= 0 && valor <= 0777) {
                            umask((mode_t)valor); 
                            }
                        else {
                            fprintf(stderr, "Error: Valor no válido\n");
                            }
                        }
                        /*>1 ARGS = MENSAJE DE ERROR*/
                    else{
                         fprintf(stderr,"Error: Demasiados argumentos\n");
                        }
                    continue;
                    }
                }
            hay_error=0;
            /*COMANDO NO EXISTE*/
            for(i=0; i<line->ncommands ; i++){
                if((strcmp("exit",line->commands[i].argv[0])==0)||(strcmp("cd",line->commands[i].argv[0])==0) ||
                        (strcmp("bg",line->commands[i].argv[0])==0) || (strcmp("umask",line->commands[i].argv[0])==0) || (strcmp("jobs",line->commands[i].argv[0])==0)){
                            fprintf(stderr,"%s: Mandato no se puede usar con pipes\n",line->commands[i].argv[0]);
                            hay_error=1;
                        }
                else if(line->commands[i].filename==NULL){
                                fprintf(stderr,"%s: No se encuentra el mandato\n",line->commands[i].argv[0]);
                                hay_error=1;
                            }
                }
            if(hay_error==1){
                continue;
                }
            if(jobs_c>=MAX_JOBS){
                fprintf(stderr,"Demasiados trabajos\n");
                continue;
                }
            if(line->ncommands > MAX_CMDS){
                fprintf(stderr,"Error: Demasiados mandatos\n");
                continue;
            }
            /*LISTA DINAMICA PARA NUMERO DE COMANDOS*/
            pids_hijos=(pid_t*) malloc(line->ncommands*sizeof(pid_t));
            if (pids_hijos == NULL) {
                perror("malloc");
                continue;
                }
            pipes=NULL;
            if(line->ncommands>1){
                /*LISTA DINAMICA PARA NUMERO DE PIPES POR COMANDO*/
                /*SOLO ACTIVO CUANDO LINE->NCOMMANDS >1*/
                pipes=(int*) malloc((line->ncommands-1)*2*sizeof(int));
                if (pipes == NULL) {
                    perror("pipes");
                    free(pids_hijos);
                    continue;
                    }
                /*ABRIR PIPES*/
                hay_error=0;
                for(j=0;j<line->ncommands-1;j++){
                   /*PARES= pipe[2*j] IMPARES= pipe[2*j+1]*/
                    if(pipe(&pipes[2*j]) == -1 ){
                        perror("pipe");
                        hay_error=1;
                        break;
                    }
                    }
                    /*SI ERROR = CERRAR TODO Y LIBERAR MEMORIA*/
                    if(hay_error==1){
                        for(k=0;k<2*j;k++){
                        close(pipes[k]);
                        }
                        free(pipes);
                        free(pids_hijos);
                        continue;
                    }
                }
            c_hijos=0;
            for(i=0; i<line->ncommands ; i++){
                /*FORK*/
                pids_hijos[i]=fork();
                
                if(pids_hijos[i]<0){
                    perror("fork");
                    break;
                    
                    }              
                /*HIJO*/
                /*setpgid = GRUPO DE PROCESOS*/
                /*USADO EN PADRE E HIJOS POR NO SABER QUIEN CORRE ANTES TRAS FORK*/
                if(pids_hijos[i]==0){
                    if(i==0){
                        setpgid(0,0);
                    }
                    else{
                        setpgid(0,pids_hijos[0]);
                    }
                    /*CAMBIAR ESTADO SIGNAL*/
                    signal(SIGINT,SIG_DFL);
                    signal(SIGTSTP,SIG_DFL);
                    signal(SIGTTOU,SIG_DFL);
                    signal(SIGTTIN,SIG_DFL);

                    /*REDIRECCION COMANDOS INTERMEDIOS*/
                    if(i>0){
                        /*INPUT*/
                        dup2(pipes[2*(i-1)],STDIN_FILENO);
                        
                        }
                    if(i<line->ncommands -1){
                        /*OUTPUT*/
                        dup2(pipes[2*i+1],STDOUT_FILENO);
                        }
                    /*REDIRECCION ENTRADA PRIMER COMANDO*/
                    if(i==0 && line->redirect_input !=NULL){
                        fd_redir=open(line->redirect_input,O_RDONLY);
                        if(fd_redir<0){
                            fprintf(stderr,"%s: Error. %s\n",line->redirect_input,strerror(errno));
                            exit(1);
                            }
                        dup2(fd_redir,STDIN_FILENO);
                        close(fd_redir);
                        }
                    /*REDIRECCION SALIDA EN ULTIMO COMANDO*/
                    if(i==line->ncommands -1 && line->redirect_output !=NULL){
                        fd_redir=open(line->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666);
                        if(fd_redir<0){
                            fprintf(stderr,"%s: Error. %s\n",line->redirect_output,strerror(errno));
                            exit(1);
                            }
                        dup2(fd_redir,STDOUT_FILENO);
                        close(fd_redir);
                        }
                    /*REDIRECCION ERROR EN ULTIMO COMANDO*/
                    if(i==line->ncommands -1 && line->redirect_error !=NULL){
                        fd_redir=open(line->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666);
                        if(fd_redir<0){
                            fprintf(stderr,"%s: Error. %s\n",line->redirect_error,strerror(errno));
                            exit(1);
                            }
                        dup2(fd_redir,STDERR_FILENO);
                        close(fd_redir);
                        }
                    /*CERRAR TODAS LAS PIPES*/
                    for(k=0;k<2*(line->ncommands- 1);k++){
                        close(pipes[k]);
                        }
                    /*EJECUTAR*/
                    execv(line->commands[i].filename,line->commands[i].argv);
                    perror("execv");
                    exit(1);
                            
                        }
                /*CONTAR NUMERO HIJOS*/
                c_hijos++;
                setpgid(pids_hijos[i], pids_hijos[0]);  
                }
            /*SI NO HIJOS CERRAR TODO Y LIBERAR*/
            if(c_hijos==0){
                for(k=0;k<2*(line->ncommands-1);k++){
                    close(pipes[k]);
                    }
                free(pids_hijos);
                free(pipes);
                continue;
                }
            /*BACKGROUND*/
            if(line->background==1){
                /* CERRAR PIPES*/
                for(k=0;k<2*(line->ncommands- 1) ;k++){
                        close(pipes[k]);
                    }
                /*CALCULAR NUMERO MAXIMO*/
                max=buscar_maximo(jobs_c,jobs);
                /*ANADIR JOB*/
                anadir_job(jobs_c,jobs,max,buf,c_hijos,"r",pids_hijos); 
                jobs_c++;      
                }
            /*FOREGROUND*/
            /*PADRE*/
            else{
                /*CERRAR PIPES*/
                for(k=0;k<2*(line->ncommands- 1) ;k++){
                        close(pipes[k]);
                    }  
                tcsetpgrp(STDIN_FILENO, pids_hijos[0]);/*CEDER TERMINAL*/
                salto=0;
                for( i=0 ; i<c_hijos ; i++){

                    /*ESPERAR PARA NUMERO DE HIJOS*/
                    pid_devuelto=waitpid(pids_hijos[i],&status,WUNTRACED);
                    if(pid_devuelto==-1){
                        pids_hijos[i]=0;
                        continue;
                    }
                    /*SI CTRL + C EN PADRE = IGNORAR*/
                    if(WIFSIGNALED(status)){
                        if(WTERMSIG(status) == SIGINT){
                            salto=1;
                        }
                        }
                    /*CTRL + Z*/ 
                    if(WIFSTOPPED(status) ){
                        /*CALCULAR MAXIMO*/
                        max=buscar_maximo(jobs_c,jobs);
                        /*ANADIR JOB*/
                        anadir_job(jobs_c,jobs,max,buf,c_hijos,"s",pids_hijos); 
                        jobs_c++; 
                        break;
                        }
                        else{
                            pids_hijos[i]=0;
                        }
                    }
                    tcsetpgrp(STDIN_FILENO, getpgrp());/*RECUPERAR TERMINAL*/
                    if(salto==1){
                        printf("\n");
                    }  
                }
            /*LIBERAR LISTAS DINAMICAS*/
            free(pids_hijos); 
            if(line->ncommands >1){
                free(pipes);  
                }        
            }
            for(i=0;i<jobs_c;i++){
                for(j=0;j<jobs[i].n_pids;j++){
                    if(jobs[i].pids[j]!=0){
                        kill(jobs[i].pids[j],SIGCONT);
                        kill(jobs[i].pids[j],SIGTERM);
                        waitpid(jobs[i].pids[j],NULL,0);
                        }
                    }
                }
        return 0;    
    }