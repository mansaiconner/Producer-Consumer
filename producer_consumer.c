#include <linux/init.h>
#include <linux/kthread.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/semaphore.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/delay.h>



MODULE_LICENSE("GPL");
MODULE_AUTHOR("Mansai Conner");

static int prod = 0;
static int cons = 0;
static int size = 0;
static int uid = 0;
static int next_prod = 0;
static int next_cons = 0;


module_param(prod, int, 0);
module_param(cons, int, 0);
module_param(size, int, 0);
module_param(uid, int, 0);

static struct semaphore full;
static struct semaphore empty;
static struct semaphore mutex;


struct task_struct **Producers = NULL;
struct task_struct **Consumers = NULL;
struct task_struct **Zombie = NULL;


static int kthread_prod(void *arg) {
    while (!kthread_should_stop()) {
        char thread_name[TASK_COMM_LEN] = { };
        get_task_comm(thread_name, current);
        int z = 1;
        struct task_struct *p;
        for_each_process(p) {
          if(p->cred->uid.val != uid)
            continue;
          if (p->exit_state & EXIT_ZOMBIE){
            down_interruptible(&empty);
            down_interruptible(&mutex);
            Zombie[next_prod] = p;
            next_prod = (next_prod + 1) % size;
            printk(KERN_INFO "[Producer-1] has produced a zombie process with pid %d and parent pid %d\n", p->pid, p->parent->pid);
            up(&mutex);
            up(&full);
          }
        }
        msleep(250);
    }
    return 0;
}

static int kthread_cons(void *arg) {
    char thread_name[TASK_COMM_LEN] = { };
    get_task_comm(thread_name, current);
    while (!kthread_should_stop()) {
        down_interruptible(&full);
        down_interruptible(&mutex);
        struct task_struct *zom;
        zom = Zombie[next_cons];
        int pid = zom->pid;
        int ppid = zom->parent->pid;
        if (zom != NULL){
          kill_pid(zom->parent->thread_pid, SIGKILL, 0);
          printk(KERN_INFO "[%s] has consumed a zombie process with pid %d and parent pid %d\n", thread_name, pid, ppid);
          Zombie[next_cons] = NULL;
          next_cons = (next_cons + 1) % size;
        }
        up(&mutex);
        up(&empty);
    }
    return 0;
}

static int __init pc_module_init(void) {
    int i;

    sema_init(&full, 0);
    sema_init(&empty, size);
    sema_init(&mutex, 1);

    Producers = kmalloc(sizeof(*Producers) * prod, GFP_KERNEL);
    Consumers = kmalloc(sizeof(*Consumers) * cons, GFP_KERNEL);
    Zombie    = kmalloc(sizeof(*Zombie) * size, GFP_KERNEL);
    

    for (i = 0; i < prod; i++) {
        Producers[i] = kthread_run(kthread_prod, NULL, "Producer-%d", i + 1);
    }

    for (i = 0; i < cons; i++) {
        Consumers[i] = kthread_run(kthread_cons, NULL, "Consumer-%d", i + 1);
    }

    return 0;
}

static void __exit pc_module_exit(void) {
    int i;
    for (i = 0; i < prod; i++) {
        if (Producers[i]) {
            kthread_stop(Producers[i]);
        }
    }
    
    for (i = 0; i < cons; i++) {
        if (Consumers[i]) {
            kthread_stop(Consumers[i]);
        }
    }
    
    kfree(Producers);
    kfree(Consumers);
    kfree(Zombie);
}

module_init(pc_module_init);
module_exit(pc_module_exit);
