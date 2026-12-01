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
int main(void) {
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
    int len;
    int max;
    int n_bg;
    int error;
    int quedan_vivos;
    int encontrado;
    mode_t mascara_actual;
    long valor;
    char *endptr;

    for(i=0;i<MAX_JOBS;i++){
        jobs[i].activo=0;
       
    }
    //LOOP
    while(1){
            //LOOP CLENAING ZOMBIE SONS

            while ((pid_devuelto = waitpid(-1, NULL, WNOHANG)) > 0) {
    for (i = 0; i < jobs_c; i++) {
        encontrado = 0;

        for (j = 0; j < jobs[i].n_pids; j++) {
            if (jobs[i].pids[j] == pid_devuelto) {
                jobs[i].pids[j] = 0;
                encontrado = 1;
                break;
            }
        }

        if (encontrado) {
            quedan_vivos = 0;
            for (j = 0; j < jobs[i].n_pids; j++) {
                if (jobs[i].pids[j] != 0) {
                    quedan_vivos = 1;
                    break;
                }
            }

            
            if (!quedan_vivos) {
                if (i == jobs_c - 1) {
                    printf("[%d]+ Done %s\n", jobs[i].numero_job, jobs[i].comando);
                }
                else if (i == jobs_c - 2) {
                    printf("[%d]- Done %s\n", jobs[i].numero_job, jobs[i].comando);
                }
                else {
                    printf("[%d] Done %s\n", jobs[i].numero_job, jobs[i].comando);
                }

                for (x = i; x < jobs_c - 1; x++) {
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
           signal(SIGINT,SIG_IGN);
           signal(SIGTSTP,SIG_IGN);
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
            if(line->ncommands == 1){
            //INTERN COMMANDS
                if(strcmp("exit",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc>1){
                        
                        fprintf(stderr,"%s: Error, demasiados argumentos para comando\n",line->commands[0].argv[0]);
                        continue;
                
                    }
                    else{
                        break;
                    }
                    }
                
                else if(strcmp("cd",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc == 1){
                        destino=getenv("HOME");
                        if(destino ==NULL){
                            fprintf(stderr,"Error a la hora de hacer getenv(`Home`)");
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
                    
                    continue;
                    }
                else if(strcmp("bg",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc==1){
                        for(i=jobs_c-1;i>=0;i--){
                            if(strcmp("Stopped",jobs[i].estado)==0){
                                for(j=0;j<jobs[i].n_pids;j++){
                                    if(jobs[i].pids[j]!=0){
                                        if(kill(jobs[i].pids[j],SIGCONT)==-1){
                                            perror("kill");
                                    
                                            
                                        }
                                    }
                                }
                                strcpy(jobs[i].estado,"Running");
                                
                                
                                if(i==jobs_c -1){
                                    printf("[%d]+ %s %s &\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);
                                }
                                else if(i==jobs_c-2){
                                    printf("[%d]- %s %s &\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);

                                }
                                else{
                                    printf("[%d] %s %s &\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);

                                }
                                break;
                                
                                
                            }
                            

                        }
                        continue;
                    }
                    else if(line->commands[0].argc==2){
                        n_bg=atoi(line->commands[0].argv[1]);
                        error=1;
                        for(i=jobs_c-1;i>=0;i--){
                            if(strcmp("Stopped",jobs[i].estado)==0 && jobs[i].numero_job==n_bg){
                                error=0;
                                for(j=0;j<jobs[i].n_pids;j++){
                                    if(jobs[i].pids[j]!=0){
                                        if(kill(jobs[i].pids[j],SIGCONT)==-1){
                                            perror("kill");
                                    
                                           
                                        }
                                    }
                                }
                                strcpy(jobs[i].estado,"Running");
                                
                                if(i==jobs_c -1){
                                    printf("[%d]+ %s %s &\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);
                                }
                                else if(i==jobs_c-2){
                                    printf("[%d]- %s %s &\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);

                                }
                                else{
                                    printf("[%d] %s %s &\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);

                                }
                                
                                break;
                                
                                
                            }
                            else if(strcmp("Running",jobs[i].estado)==0 && jobs[i].numero_job==n_bg){
                                error=0;
                                break;
                            }
                            
                            
                            

                        }
                        if(error==1){
                            fprintf(stderr,"Error: Numero de job %d no encontrado\n",n_bg);
                        }
                        

                        

                    }
                    else{
                        fprintf(stderr,"Error: Demasiados argumentos\n ");
                    }
                    continue;
                    }
                else if(strcmp("jobs",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc>1){
                        fprintf(stderr,"Error: el mandato jobs no acpeta argumentos\n");
                    }
                    for(i=0;i<jobs_c;i++){
                    
                            if(i==jobs_c-1){
                                printf("[%d]+ %s %s\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);
                            }
                            else if(i==jobs_c -2){
                            
                                printf("[%d]- %s %s\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);
                            }
                            else{
                                printf("[%d] %s %s\n",jobs[i].numero_job,jobs[i].estado,jobs[i].comando);
                            }
                        
                    }
                    continue;
                    }
                else if(strcmp("umask",line->commands[0].argv[0])==0){
                    if(line->commands[0].argc==1){
                        mascara_actual=umask(0);
                        umask(mascara_actual);
                        printf("%04o\n", mascara_actual);
                    }
                    else if (line->commands[0].argc == 2) {
                        valor = strtol(line->commands[0].argv[1], &endptr, 8);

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
                    else{
                         fprintf(stderr,"Error: Demasiados argumentos\n ");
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
            //DYNAMIC LIST FOR NUMBER OF COMMANDS
            my_pid=(pid_t*) malloc(line->ncommands*sizeof(pid_t));
            if(line->ncommands>1){
                //DYNAMIC LIST FOR NUMBER OF PIPES PER COMMAND
                //ONLY ACTIVE WHEN LINE->NCOMMANDS >1
                pipes=(int*) malloc((line->ncommands-1)*2*sizeof(int));
                if (pipes == NULL) {
                    perror("pipes");
                    continue;
                    }
                //OPEN PIPES
                for(j=0;j<line->ncommands-1;j++){
                    pipe(&pipes[2*j]);// PARES= pipe[2*j] IMPARES= pipe[2*j+1]
                    }
                }
            if (my_pid == NULL) {
                perror("malloc");
                continue;
                }
            
            c_hijos=0;
            if(line->ncommands > MAX_CMDS){
                fprintf(stderr,"Error: Demasiados mandatos");
                continue;
            }
            for(i=0; i<line->ncommands ; i++){
                
                my_pid[i]=fork();
                
                if(my_pid[i]<0){
                    perror("fork");
                    break;
                    
                    }
                //SON
                else if(my_pid[i]==0){
                    if(line->background==0){
                        signal(SIGINT,SIG_DFL);
                        signal(SIGTSTP,SIG_DFL);
                    }
                    
                    
                    //MIDDLE COMMAND REDIRECTIONS
                    if(i>0){
                        dup2(pipes[2*(i-1)],STDIN_FILENO);
                        
                    }
                    
                    if(i<line->ncommands -1){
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
                    //COUNT NUMEBR OF HIJOS
                    c_hijos++;
                    }
            //BACKGROUND
            if(line->background==1){
                for(k=0;k<2*(line->ncommands- 1) ;k++){
                        close(pipes[k]);
                    }
                max=0;
                for(i=0;i<jobs_c;i++){
                    if(jobs[i].numero_job > max){
                        max=jobs[i].numero_job;
                    }
                }
                        
                        jobs[jobs_c].numero_job=max+1;
                        for(i=0;i<line->ncommands;i++){
                            jobs[jobs_c].pids[i]=my_pid[i];

                        }
                        jobs[jobs_c].n_pids=line->ncommands;
                        jobs[jobs_c].activo=1;
                        strcpy(jobs[jobs_c].comando, buf);    
                        len = strlen(jobs[jobs_c].comando);
                        while (len > 0 && (jobs[jobs_c].comando[len - 1] == '&' || 
                            jobs[jobs_c].comando[len - 1] == ' ' || 
                            jobs[jobs_c].comando[len - 1] == '\t')) {
                            jobs[jobs_c].comando[len - 1] = '\0';
                            len--;
                            }               
                        
                        strcpy(jobs[jobs_c].estado,"Running");
                        printf("[%d]\n",jobs[jobs_c].pids[jobs[jobs_c].n_pids-1]);
                        jobs_c++; 
                        
                        
                    
                    
                }
                
            //FOREGORUND
            //FATHER
            else{
                //CLOSE ALL PIPES
                for(k=0;k<2*(line->ncommands- 1) ;k++){
                        close(pipes[k]);
                    }  
                for( i=0 ; i<c_hijos ; i++){

                    //WAIT FOR NUMBER OF HIJOS

                    waitpid(my_pid[i],&status,WUNTRACED);
                    if(WIFSIGNALED(status)){
                        printf("\n");
                        break;
                    }
                    if(WIFSTOPPED(status) ){
                        
                        max=0;
                        for(k=0;k<jobs_c;k++){
                        if(jobs[k].numero_job > max){
                            max=jobs[k].numero_job;
                            }
                        }
                        
                        jobs[jobs_c].numero_job=max+1;
                        for(i=0;i<line->ncommands;i++){
                            jobs[jobs_c].pids[i]=my_pid[i];

                        }
                        jobs[jobs_c].n_pids=line->ncommands;
                        jobs[jobs_c].activo=1;
                        strcpy(jobs[jobs_c].comando, buf);    
                        len = strlen(jobs[jobs_c].comando);
                        while (len > 0 && (jobs[jobs_c].comando[len - 1] == '&' || 
                            jobs[jobs_c].comando[len - 1] == ' ' || 
                            jobs[jobs_c].comando[len - 1] == '\t')) {
                            jobs[jobs_c].comando[len - 1] = '\0';
                            len--;
                            }
                            
                        strcpy(jobs[jobs_c].estado,"Stopped");
                        printf("\n[%d]+  Stopped                 %s\n",jobs[jobs_c].numero_job, jobs[jobs_c].comando);
                        jobs_c++;
                                
                                
                                
                    
                            
                            break;
                            }
                    }
                      
                }
            //FREE DYNAMIC LISTS
            free(my_pid); 
            if(line->ncommands >1){
                free(pipes);  
            }
            
                    
            }
            
        
        return 0;
        
}