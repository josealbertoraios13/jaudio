#include <alsa/asoundlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <signal.h>

#define MAX_JACKS 32
#define NAME_SIZE 64

typedef struct {
    snd_ctl_elem_id_t *id; /* alocado via snd_ctl_elem_id_malloc*/
    char name[NAME_SIZE];
    int last_state; /*-1 = desconhecido, 0 = fora, 1 = plugado*/
} jack_t;

static volatile sig_atomic_t g_running = 1;

static void handle_signal(int sig){
    (void)sig;
    g_running = 0;
}

static void timestamp(char *buf, size_t len){
    time_t t = time(NULL);
    struct tm tm_info;
    localtime_r(&t, &tm_info);
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", &tm_info);
}

/* Lê o valor booleano atual de um elemento de controle (0 ou 1)*/

static int read_jack_state(snd_ctl_t *ctl, snd_ctl_elem_id_t *id){
    snd_ctl_elem_value_t *value;
    snd_ctl_elem_value_alloca(&value);
    snd_ctl_elem_value_set_id(value, id);
    
    if(snd_ctl_elem_read(ctl, value) < 0){
        return -1;
    }

    return snd_ctl_elem_value_get_boolean(value, 0);
}

/* Varre todos os controles da placa e guarda os parecem ser jacks.*/
static int discover_jacks(snd_ctl_t *ctl, jack_t *jacks, int max){
    snd_ctl_elem_list_t *list;
    snd_ctl_elem_list_alloca(&list);

    if(snd_ctl_elem_list(ctl, list) < 0){
        fprintf(stderr, "Erro ao listar controles. \n");
        return 0;
    }

    int count = snd_ctl_elem_list_get_count(list);
    if(snd_ctl_elem_list_alloc_space(list, count) < 0){
        fprintf(stderr, "Erro ao alocar espaço para lista de controles\n");
        return 0;
    }

    if(snd_ctl_elem_list(ctl, list) < 0){
        fprintf(stderr, "Erro ao ler controles.\n");
        snd_ctl_elem_list_free_space(list);
        return 0;
    }

    int n = 0;
    for (int i = 0; i < count && n < max; i++)
    {
        const char *name = snd_ctl_elem_list_get_name(list, i);

        /*
            Controles de jack no ALSA HDA terminam com "Jack" ou
            "Jack Presence" (ex: "Headphone jack", "Front Mic Jack", "Line Out Jack", "Front Headphone Jack)"
        */
        if(strstr(name, "Jack") != NULL){
            snd_ctl_elem_id_t *id;
            if(snd_ctl_elem_id_malloc(&id) < 0){
                continue;
            }

            snd_ctl_elem_list_get_id(list, i, id);

            jacks[n].id = id;
            strncpy(jacks[n].name, name, sizeof(jacks[n].name) - 1);
            jacks[n].name[sizeof(jacks[n].name) - 1] = '\0';
            jacks[n].last_state = read_jack_state(ctl, id);
            n++;
        }
    }
    
    snd_ctl_elem_list_free_space(list);
    return n;
}

static void print_usage(const char *prog){
    printf("Uso: %s [hw:N] [--list]\n", prog);
    printf("    hw:N    placa ALSA a monitorar (padrão: hw:0)\n");
    printf("    --list  apenas lista os jacks encontrados e sai\n");
}

int main(int argc,  char **argv){
    const char *card = "hw:0";
    int list_only = 0;

    for (int i = 1; i < argc; i++)
    {
        if(strcmp(argv[i], "--list") == 0){
            list_only = 1;
        }else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0){
            print_usage(argv[0]);
            return 0;
        }else{
            card = argv[i];
        }
    }
    
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    snd_ctl_t *ctl;
    int err = snd_ctl_open(&ctl, card,  SND_CTL_READONLY);

    if (err < 0){
        fprintf(stderr, "Erro ao abrir placa '%s': %s\n", card, snd_strerror(err));
        fprintf(stderr, "Dica: rode 'aplay -1' para ver as placas disponiveis.\n");
        return 1;
    }

    jack_t jacks[MAX_JACKS];
    int njacks = discover_jacks(ctl, jacks, MAX_JACKS);

    if(njacks == 0){
        fprintf(stderr, "Nenhum controle de jack encontrado em '%s'.\n", card);
        fprintf(stderr, "Rode 'amixer -c 0 controls | grep -i jack' para conferir manualmente,\n");
        fprintf(stderr, "ou tente outra placa (ex: hw:1) se você tiver mais de uma.\n");
        snd_ctl_close(ctl);
        return 1;
    }

    printf("jacks encontrados em %s: \n", card);
    for (int i = 0; i < njacks; i++)
    {
        printf("    [%d] %-30s estado inicial: %s.\n", i, jacks[i].name, jacks[i].last_state > 0 ? "PLUGADO" : jacks[i].last_state == 0 ? "vazio" : "desconhecido");
    }

    if(list_only){
        snd_ctl_close(ctl);
        return 0;
    }

    /* Inscreve para receber eventos de mudanca de valor dos controles.*/
    if(snd_ctl_subscribe_events(ctl, 1) < 0){
        fprintf(stderr, "Erro ao se inscrever para eventos de controle.\n");
        snd_ctl_close(ctl);
        return 1;
    }

    int npfds = snd_ctl_poll_descriptors_count(ctl);
    struct  pollfd *pfds = calloc(npfds, sizeof(struct pollfd));
    
    if(!pfds){
        fprintf(stderr, "Erro de memória.\n");
        snd_ctl_close(ctl);
        return 1;
    }

    snd_ctl_poll_descriptors(ctl, pfds, npfds);

    printf("\n Moniorando... (ctrl+c para sair)\n\n");
    fflush(stdout);

    while (g_running)
    {
        int ret = poll(pfds, npfds, 1000); /* timeout de 1s para checar g_running*/
        if(ret < 0){
            if(errno == EINTR){
                continue;
            }

            perror("poll");
            break;
        }

        if(ret == 0){ /* timeout, so continua o loop*/
            continue;
        }

        unsigned short revents;

        if(snd_ctl_poll_descriptors_revents(ctl, pfds, npfds, &revents) < 0){
            continue;
        }

        if(!(revents & POLLIN)){
            continue;
        }

        snd_ctl_event_t *event;
        snd_ctl_event_alloca(&event);

        while (snd_ctl_read(ctl, event) > 0)
        {
            if(snd_ctl_event_elem_get_mask(event) & SND_CTL_EVENT_MASK_VALUE){
                unsigned int numid = snd_ctl_event_elem_get_numid(event);
            
                for (int i = 0; i < njacks; i++)
                {
                    if(snd_ctl_elem_id_get_numid(jacks[i].id) == numid){
                        int state = read_jack_state(ctl, jacks[i].id);

                        if(state != jacks[i].last_state){
                            char ts[32];
                            timestamp(ts, sizeof(ts));
                            printf("[%s] %-30s -> %s\n", ts, jacks[i].name, state > 0 ? "PLUGADO" : "DESCONECTADO");
                            fflush(stdout);

                            /*
                                TODO: disparar ação customizada
                            */

                            jacks[i].last_state = state;
                        }
                        break;
                    }
                }  
            }
        }
    }
    
    printf("\nEncerrando.\n");
    free(pfds);

    for (int i = 0; i < njacks; i++)
    {
        snd_ctl_elem_id_free(jacks[i].id);
    }
    
    snd_ctl_close(ctl);
    return 0;
}