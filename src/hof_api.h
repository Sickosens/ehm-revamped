/* The Hall of Fame for other modules (hof.inc, out/HOF_API.md). Game thread, any day; 0 before a career is loaded or when [hof] enabled=0 */
#ifndef HOF_API_H
#define HOF_API_H
int hof_year(int pid);         /* year in which this person was elected to the Hockey Hall of Fame, 0 = not in. Checks the birthday: a retired man's number goes to a new person */
int hof_is_builder(int pid);   /* 1 = as a coach or manager */
#endif
