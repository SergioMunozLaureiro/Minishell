#include "parser.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <stdbool.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>

//CONSTS
#define PATH_MAX 4096
#define MAX_JOBS 64
#define MAX_CMDS 25
typedef struct{
    int activo; // 1 active, 0 no active
    char comando[1024];
    pid_t pids[MAX_CMDS];
    int n_pids;
    int numero_job;
    
    char estado[64];
}tjobs;

void show_jobs(int numero_job, char *state, char *command,int jobs_c, int i){
    if (i == jobs_c - 1) {//LAST JOB
        printf("[%d]+ %s %s\n", numero_job, state,command);
        }
    else if (i == jobs_c - 2) {//PENULTIMATE JOB
        printf("[%d]- %s %s\n", numero_job, state,command);
        }
    else {//REST JOBS
        printf("[%d] %s %s\n", numero_job, state,command);
        }
    }
//add_job(jobs_c,jobs,max,buf,line->ncommands);
void add_job(int jobs_c,tjobs *jobs ,int max, char *buf, int c_hijos, char *state,pid_t *my_pid){
    int i;
    int len;
    jobs[jobs_c].numero_job=max+1;
    for(i=0;i<c_hijos;i++){
        jobs[jobs_c].pids[i]=my_pid[i];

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
    if(strcmp(state,"s")==0){
        strcpy(jobs[jobs_c].estado,"Stopped");
    printf("\n[%d]+  Stopped                 %s\n",jobs[jobs_c].numero_job, jobs[jobs_c].comando);
        } 
    else if(strcmp(state,"r")==0){
        strcpy(jobs[jobs_c].estado,"Running");
        printf("[%d]\n",jobs[jobs_c].pids[jobs[jobs_c].n_pids-1]);
        }
    }

    

int main(void) {
    //VARIABLES
    char buf[1024];
    char ruta[PATH_MAX];
    tline *line;
    int *pipes;
    pid_t *my_pid;
    int c_hijos;
    int i,j,k,x;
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
    
    //INITIALIZE JOBS
    for(i=0;i<MAX_JOBS;i++){
        jobs[i].activo=0;
       
    }
    //SIGNALS
    //BACKGROUND & FATHER = IGNORE SIGNALS
    signal(SIGINT,SIG_IGN);
    signal(SIGTSTP,SIG_IGN);
    signal(SIGTTOU,SIG_IGN);
    signal(SIGTTIN,SIG_IGN);
    //MAIN LOOP
    while(1){
            //LOOP CLENAING ZOMBIE SONS
            while ((pid_devuelto = waitpid(-1, NULL, WNOHANG)) > 0) {
                for (i = 0; i < jobs_c; i++) {
                    encontrado = 0;

                    for (j = 0; j < jobs[i].n_pids; j++) {//LOOP TO FIND PID
                        if (jobs[i].pids[j] == pid_devuelto) {
                            jobs[i].pids[j] = 0;
                            encontrado = 1;
                            break;
                            }
                        }
                    if (encontrado) {
                        quedan_vivos = 0; //VERIFY EVERY PID OF THE COMMAND ARE DEAD
                        for (j = 0; j < jobs[i].n_pids; j++) {
                            if (jobs[i].pids[j] != 0) {
                                quedan_vivos = 1;
                                break;
                                }
                            }
                    if (!quedan_vivos) {//IF EVERY PID OF THE COMMAND DEAD

                        show_jobs(jobs[i].numero_job,"Done",jobs[i].comando,jobs_c,i);
                        for (x = i; x < jobs_c - 1; x++) {//DISPLACE OTHER JOBS IN ARRAY
                            jobs[x] = jobs[x + 1];
                            }
                        jobs[jobs_c - 1].activo = 0;
                        jobs_c--;
                        }
                    break;
                        }
                    }
                }   
            //PROMPT
           printf("msh> ");
           fflush(stdout);
           
           //READ KEYBOARD
           if( fgets(buf,sizeof(buf),stdin)==NULL){
            break;
            }
            buf[strcspn(buf, "\n")] = '\0';
            //USE parser.h
            line = tokenize(buf);
            if (line == NULL) {
                continue;
                }

            //NO COMMANDS
            if(line->ncommands == 0) {
                continue;
                }

            //ONE COMMAND
            if(line->ncommands == 1){
            //INTERN COMMANDS
                //EXIT
                if(strcmp("exit",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc>1){
                        
                        fprintf(stderr,"%s: Error, demasiados argumentos para comando\n",line->commands[0].argv[0]);
                        continue;
                        }
                    else{
                        break;
                        }
                    }
                //CD
                else if(strcmp("cd",line->commands[0].argv[0])==0){
                    //NO ARGS= \HOME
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
                    //ONE ARG = ROUTE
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
                    //>1 ARG = ERROR MESSAGE
                    else{
                        fprintf(stderr,"Error: Demasiados argumentos\n");
                        }
                    
                    continue;
                    }
                //BG
                else if(strcmp("bg",line->commands[0].argv[0])==0){
                    //NO ARGS = FIRST STOPPED
                    if(line->commands[0].argc==1){
                        for(i=jobs_c-1;i>=0;i--){// SEARCH FIRST JOB STOPPED
                            if(strcmp("Stopped",jobs[i].estado)==0){
                                for(j=0;j<jobs[i].n_pids;j++){
                                    if(jobs[i].pids[j]!=0){
                                        if(kill(jobs[i].pids[j],SIGCONT)==-1){//SIGNAL CHANGE FROM STOPPED TO BACKGROUND
                                            perror("kill"); 
                                            }
                                        }
                                    }
                                //CHANGE JOB STATE
                                strcpy(jobs[i].estado,"Running");
                                //SHOW MESSAGE
                                show_jobs(jobs[i].numero_job,jobs[i].estado,jobs[i].comando,jobs_c,i);
                                break;
                                }
                            }
                        continue;
                        }
                    //1 ARG = JOB RESUMED
                    else if(line->commands[0].argc==2){
                        n_bg=atoi(line->commands[0].argv[1]); //CHANGE ARG TO INT
                        error=1;
                        for(i=jobs_c-1;i>=0;i--){
                            if(strcmp("Stopped",jobs[i].estado)==0 && jobs[i].numero_job==n_bg){//SEARCH FOR JOB SPECIFIC TO BE STOPPED
                                error=0;
                                for(j=0;j<jobs[i].n_pids;j++){
                                    if(jobs[i].pids[j]!=0){
                                        if(kill(jobs[i].pids[j],SIGCONT)==-1){//SIGNAL PASS JOB FROM STOPPED TO BACKGROUND
                                            perror("kill");
                                            }
                                        }
                                    }
                                //CHANGE JOB STATE
                                strcpy(jobs[i].estado,"Running");
                                //SHOW MESSAGE
                                show_jobs(jobs[i].numero_job,jobs[i].estado,jobs[i].comando,jobs_c,i);
                                break;
                                }
                            else if(strcmp("Running",jobs[i].estado)==0 && jobs[i].numero_job==n_bg){//JOB IS CURRENTLY RUNNING=IGNORE
                                error=0;
                                break;
                                }
                            }
                        //JOB DO NOT FOUND
                        if(error==1){
                            fprintf(stderr,"Error: Numero de job %d no encontrado\n",n_bg);
                            }
                        }
                    //>1 ARGS = ERROR MESSAGE
                    else{
                        fprintf(stderr,"Error: Demasiados argumentos\n");
                        }
                    continue;
                    }
                //JOBS
                else if(strcmp("jobs",line->commands[0].argv[0])==0){
                    //>1 ARGS = ERROR MESSAGE
                    if(line->commands[0].argc>1){
                        fprintf(stderr,"Error: el mandato jobs no acepta argumentos\n");
                        continue;
                        }
                    //SHOW JOBS
                    for(i=0;i<jobs_c;i++){
                            show_jobs(jobs[i].numero_job,jobs[i].estado,jobs[i].comando,jobs_c,i);
                        }
                    continue;
                    }
                //UMASK
                else if(strcmp("umask",line->commands[0].argv[0])==0){
                    //NO ARGS = SHOW ACTUAL MASK
                    if(line->commands[0].argc==1){
                        mascara_actual=umask(0);
                        umask(mascara_actual);
                        printf("%04o\n", mascara_actual);
                        }
                    // 1 ARG = CHANGE MASK
                    else if (line->commands[0].argc == 2) {
                        valor = strtol(line->commands[0].argv[1], &endptr, 8); //CHANGE STRING TO OCTAL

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
                        //>1 ARGS = ERROR MESSAGE
                    else{
                         fprintf(stderr,"Error: Demasiados argumentos\n");
                        }
                    continue;
                    }
                }
            hay_error=0;
            //COMMAND DO NOT EXIST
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
            //DYNAMIC LIST FOR NUMBER OF COMMANDS
            my_pid=(pid_t*) malloc(line->ncommands*sizeof(pid_t));
            if (my_pid == NULL) {
                perror("malloc");
                continue;
                }
            pipes=NULL;
            if(line->ncommands>1){
                //DYNAMIC LIST FOR NUMBER OF PIPES PER COMMAND
                //ONLY ACTIVE WHEN LINE->NCOMMANDS >1
                pipes=(int*) malloc((line->ncommands-1)*2*sizeof(int));
                if (pipes == NULL) {
                    perror("pipes");
                    free(my_pid);
                    continue;
                    }
                //OPEN PIPES
                hay_error=0;
                for(j=0;j<line->ncommands-1;j++){
                   // PARES= pipe[2*j] IMPARES= pipe[2*j+1]
                    if(pipe(&pipes[2*j]) == -1 ){
                        perror("pipe");
                        hay_error=1;
                        break;
                    }
                    }
                    if(hay_error==1){
                        for(k=0;k<2*j;k++){
                        close(pipes[k]);
                        }
                        free(pipes);
                        free(my_pid);
                        continue;
                    }
                }
            
            
            
            c_hijos=0;
            
            for(i=0; i<line->ncommands ; i++){
                
                //FORK
                my_pid[i]=fork();
                
                if(my_pid[i]<0){
                    perror("fork");
                    break;
                    
                    }
                setpgid(my_pid[i], my_pid[0]);                
                //SON
                if(my_pid[i]==0){
                    if(i==0){
                        setpgid(0,0);

                    }
                    else{
                        setpgid(0,my_pid[0]);
                    }
                    
                    signal(SIGINT,SIG_DFL);
                    signal(SIGTSTP,SIG_DFL);
                    signal(SIGTTOU,SIG_DFL);
                    signal(SIGTTIN,SIG_DFL);
                        
                    
                    
                    //MIDDLE COMMAND REDIRECTIONS
                    if(i>0){
                        //INPUT
                        dup2(pipes[2*(i-1)],STDIN_FILENO);
                        
                        }
                    
                    if(i<line->ncommands -1){
                        //OUTPUT
                        dup2(pipes[2*i+1],STDOUT_FILENO);
                        }
                    //FIRST COMMAND INPUT REDIRECTION
                    if(i==0 && line->redirect_input !=NULL){
                        
                        fd_redir=open(line->redirect_input,O_RDONLY);
                        if(fd_redir<0){
                            fprintf(stderr,"%s: Error. %s\n",line->redirect_input,strerror(errno));
                            exit(1);
                            }
                        dup2(fd_redir,STDIN_FILENO);
                        close(fd_redir);
                        }
                    //LAST COMMAND OUTPUT REDIRECTION
                    if(i==line->ncommands -1 && line->redirect_output !=NULL){
                        fd_redir=open(line->redirect_output, O_WRONLY | O_CREAT | O_TRUNC, 0666);
                        if(fd_redir<0){
                            fprintf(stderr,"%s: Error. %s\n",line->redirect_output,strerror(errno));
                            exit(1);
                            }
                        dup2(fd_redir,STDOUT_FILENO);
                        close(fd_redir);
                        }
                    //LAST COMMAND ERROR REDIRECTION
                    if(i==line->ncommands -1 && line->redirect_error !=NULL){
                        fd_redir=open(line->redirect_error, O_WRONLY | O_CREAT | O_TRUNC, 0666);
                        if(fd_redir<0){
                            fprintf(stderr,"%s: Error. %s\n",line->redirect_error,strerror(errno));
                            exit(1);
                            }
                        dup2(fd_redir,STDERR_FILENO);
                        close(fd_redir);
                        }
                    //CLOSE ALL PIPES
                    for(k=0;k<2*(line->ncommands- 1);k++){
                        close(pipes[k]);
                        }
                    //EXECUTE
                    execv(line->commands[i].filename,line->commands[i].argv);
                    perror("execv");
                    exit(1);
                            
                        }
                    //COUNT NUMBER OF SONS
                    c_hijos++;
                    }
            //BACKGROUND

            if(line->background==1){
                //CLOSE ALL PIPES
                for(k=0;k<2*(line->ncommands- 1) ;k++){
                        close(pipes[k]);
                    }
                //MAX NUMBER TO ASSIGN JOB NUMBER
                max=0;
                for(i=0;i<jobs_c;i++){
                    
                    if(jobs[i].numero_job > max){
                        max=jobs[i].numero_job;
                        }
                    }
                //ADD JOB
                add_job(jobs_c,jobs,max,buf,c_hijos,"r",my_pid); 
                jobs_c++;      
                }
                
            //FOREGORUND
            //FATHER
            else{
                //CLOSE ALL PIPES
                for(k=0;k<2*(line->ncommands- 1) ;k++){
                        close(pipes[k]);
                    }  
                tcsetpgrp(STDIN_FILENO, my_pid[0]);//CEDER TERMINAL
                salto=0;
                for( i=0 ; i<c_hijos ; i++){

                    //WAIT FOR NUMBER OF SONS
                    waitpid(my_pid[i],&status,WUNTRACED);
                    //IF CTRL + C IN FATHER == IGNORE
                    if(WIFSIGNALED(status)){
                        if(WTERMSIG(status) == SIGINT){
                            salto=1;
                        }
                        }
                    //CTRL + Z 
                    if(WIFSTOPPED(status) ){
                        //MAX NUMBER TO ASSIGN JOB NUMBER
                        max=0;
                        for(k=0;k<jobs_c;k++){
                            if(jobs[k].numero_job > max){
                                max=jobs[k].numero_job;
                                }
                            }
                        
                        //ADD JOB
                        add_job(jobs_c,jobs,max,buf,c_hijos,"s",my_pid); 
                        jobs_c++; 
                        break;
                        }
                        else{
                            my_pid[i]=0;
                        }
                    }
                    tcsetpgrp(STDIN_FILENO, getpgrp());//RECUPERAR TERMINAL
                    if(salto==1){
                        printf("\n");
                    }  
                }
            //FREE DYNAMIC LISTS
            free(my_pid); 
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