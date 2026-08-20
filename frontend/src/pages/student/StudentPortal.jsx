import React, { useState } from 'react';
import api from '../../api/api';
import { useToast } from '../../components/Toast';
import { Search, Calendar, GraduationCap, CheckCircle } from 'lucide-react';

export default function StudentPortal() {
    const [activeTab, setActiveTab] = useState('search');
    
    return (
        <div className="bg-white rounded-lg shadow min-h-[70vh] flex">
            <div className="w-64 border-r p-4 space-y-2 bg-gray-50 rounded-l-lg">
                <button onClick={() => setActiveTab('search')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'search' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><Search size={18}/> Course Search</button>
                <button onClick={() => setActiveTab('timetable')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'timetable' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><Calendar size={18}/> Timetable</button>
                <button onClick={() => setActiveTab('grades')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'grades' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><GraduationCap size={18}/> Grades & Degree</button>
            </div>
            <div className="flex-1 p-6">
                {activeTab === 'search' && <CourseSearch />}
                {activeTab === 'timetable' && <Timetable />}
                {activeTab === 'grades' && <Grades />}
            </div>
        </div>
    );
}

function CourseSearch() {
    const { addToast } = useToast();
    const [courses, setCourses] = useState([]);
    const [enrolledCourseIds, setEnrolledCourseIds] = useState(new Set());
    const [pendingCourseIds, setPendingCourseIds] = useState(new Set());
    const [waitlistedCourseIds, setWaitlistedCourseIds] = useState(new Set());
    const [searchQuery, setSearchQuery] = useState('');
    const [departmentFilter, setDepartmentFilter] = useState('All Departments');
    const [loading, setLoading] = useState(true);

    React.useEffect(() => {
        Promise.all([
            api.get('/api/courses/catalog').catch(() => []),
            api.get('/api/schedule/student').catch(() => []),
            api.get('/api/academic/records/student').catch(() => null)
        ])
        .then(([catalogData, scheduleData, academicData]) => {
            const gradedCourses = new Set(academicData?.courses?.map(c => c.courseId) || []);
            const validCatalog = (Array.isArray(catalogData) ? catalogData : []).filter(c => {
                const cId = c.id || c.courseId || c.code;
                return !gradedCourses.has(cId);
            });
            
            setCourses(validCatalog);
            
            const scheduleArr = Array.isArray(scheduleData) ? scheduleData : [];
            const enrolled = new Set(scheduleArr.map(s => s.courseId || s.courseCode).filter(Boolean));
            setEnrolledCourseIds(enrolled);
            
            setLoading(false);
        })
        .catch(err => {
            addToast('Failed to load data from backend', 'error');
            setLoading(false);
        });
    }, []);

    React.useEffect(() => {
        if (pendingCourseIds.size === 0) return;

        const interval = setInterval(() => {
            api.get('/api/schedule/student')
               .then(scheduleData => {
                   const scheduleArr = Array.isArray(scheduleData) ? scheduleData : [];
                   const enrolled = new Set(scheduleArr.map(s => s.courseId || s.courseCode).filter(Boolean));
                   setEnrolledCourseIds(enrolled);

                   setPendingCourseIds(prev => {
                       const next = new Set(prev);
                       for (let cId of next) {
                           if (enrolled.has(cId)) {
                               next.delete(cId);
                           }
                       }
                       return next;
                   });
               })
               .catch(() => {});
        }, 1500);

        return () => clearInterval(interval);
    }, [pendingCourseIds]);

    const handleAction = async (action, courseId) => {
        try {
            const res = await api.post(`/api/enrollment/${action.toLowerCase()}`, { courseId });
            
            const resMessage = res?.message || res?.data?.message;
            if (resMessage === 'WAITLISTED') {
                addToast(`Course is full. You have been added to the waitlist for ${courseId}`, 'success');
                setWaitlistedCourseIds(prev => new Set(prev).add(courseId));
            } else {
                addToast(`${action} requested for ${courseId} successfully`, 'success');
                
                if (action === 'Enroll') {
                    setPendingCourseIds(prev => new Set(prev).add(courseId));
                } else {
                    setEnrolledCourseIds(prev => {
                        const next = new Set(prev);
                        next.delete(courseId);
                        return next;
                    });
                    setPendingCourseIds(prev => {
                        const next = new Set(prev);
                        next.delete(courseId);
                        return next;
                    });
                    setWaitlistedCourseIds(prev => {
                        const next = new Set(prev);
                        next.delete(courseId);
                        return next;
                    });
                }
            }
        } catch (err) {
            let errorMsg = 'An error occurred';
            if (typeof err === 'string') {
                errorMsg = err;
            } else if (err?.response?.data?.message) {
                errorMsg = err.response.data.message;
            } else if (err?.message) {
                errorMsg = err.message;
            }
            addToast(errorMsg, 'error');
        }
    };

    if (loading) return <div>Loading courses from backend...</div>;

    const departments = ['All Departments', ...new Set(courses.map(c => c.dept || c.department || 'N/A'))];
    
    const filteredCourses = courses.filter(c => {
        const cId = c.id || c.courseId || c.code;
        const matchesSearch = (c.title || c.name || '').toLowerCase().includes(searchQuery.toLowerCase()) || cId.toLowerCase().includes(searchQuery.toLowerCase());
        const matchesDept = departmentFilter === 'All Departments' || (c.dept || c.department || 'N/A') === departmentFilter;
        return matchesSearch && matchesDept;
    });

    return (
        <div>
            <h2 className="text-xl font-bold mb-4">Course Search & Register</h2>
            <div className="flex gap-4 mb-6">
                <input type="text" placeholder="Search keyword..." value={searchQuery} onChange={(e) => setSearchQuery(e.target.value)} className="border p-2 rounded flex-1"/>
                <select value={departmentFilter} onChange={(e) => setDepartmentFilter(e.target.value)} className="border p-2 rounded">
                    {departments.map(d => <option key={d} value={d}>{d}</option>)}
                </select>
            </div>
            {filteredCourses.length === 0 ? (
                <div className="text-gray-500 italic">No courses match your search criteria.</div>
            ) : (
                <div className="space-y-4">
                    {filteredCourses.map(c => {
                        const cId = c.id || c.courseId || c.code;
                        const isEnrolled = enrolledCourseIds.has(cId);
                        const isPending = pendingCourseIds.has(cId);
                        const isWaitlisted = waitlistedCourseIds.has(cId);
                        
                        return (
                            <div key={cId} className="border p-4 rounded flex justify-between items-center hover:bg-gray-50">
                                <div>
                                    <h3 className="font-bold text-lg">{cId} - {c.title || c.name}</h3>
                                    <p className="text-sm text-gray-500">Dept: {c.dept || c.department || 'N/A'}</p>
                                    <span className="text-xs font-semibold px-2 py-1 rounded bg-blue-100 text-blue-800">
                                        Capacity: {c.capacity}
                                    </span>
                                </div>
                                <div className="flex gap-2">
                                    {isWaitlisted ? (
                                        <button disabled className="bg-purple-600 text-white px-4 py-2 rounded text-sm cursor-not-allowed">Waitlisted</button>
                                    ) : isPending ? (
                                        <button disabled className="bg-yellow-500 text-white px-4 py-2 rounded text-sm cursor-not-allowed">Pending</button>
                                    ) : isEnrolled ? (
                                        <button onClick={() => handleAction('Drop', cId)} className="border border-red-600 text-red-600 px-4 py-2 rounded text-sm hover:bg-red-50">Drop</button>
                                    ) : (
                                        <button onClick={() => handleAction('Enroll', cId)} className="bg-green-600 text-white px-4 py-2 rounded text-sm hover:bg-green-700">Enroll</button>
                                    )}
                                </div>
                            </div>
                        );
                    })}
                </div>
            )}
        </div>
    );
}

function Timetable() {
    const { addToast } = useToast();
    const [schedule, setSchedule] = useState([]);
    const [loading, setLoading] = useState(true);

    const currentDate = new Date();
    const year = currentDate.getFullYear();
    const month = currentDate.getMonth();
    const daysInMonth = new Date(year, month + 1, 0).getDate();
    const firstDayOfMonth = new Date(year, month, 1).getDay();
    const monthName = currentDate.toLocaleString('default', { month: 'long' });

    React.useEffect(() => {
        api.get('/api/schedule/student')
           .then(data => {
               const rawSchedule = Array.isArray(data) ? data : [];
               const classes = [];
               
               const dayMap = { 'Sun': 0, 'Mon': 1, 'Tue': 2, 'Wed': 3, 'Thu': 4, 'Fri': 5, 'Sat': 6 };
               
               rawSchedule.forEach(s => {
                   if (s.timeslots && Array.isArray(s.timeslots)) {
                       s.timeslots.forEach(t => {
                           const [day, time] = t.split(' ');
                           if (dayMap[day] !== undefined) {
                               classes.push({
                                   dayIndex: dayMap[day],
                                   courseCode: s.courseId || s.courseCode,
                                   time: time
                               });
                           }
                       });
                   }
               });
               
               setSchedule(classes);
               setLoading(false);
           })
           .catch(err => {
               addToast('Failed to load schedule from backend', 'error');
               setLoading(false);
           });
    }, []);

    if (loading) return <div>Loading schedule from backend...</div>;

    return (
        <div>
            <h2 className="text-xl font-bold mb-4">{monthName} {year} Schedule</h2>
            <div className="bg-white rounded shadow p-4 overflow-x-auto">
                <div className="flex gap-4 mb-4 border-b pb-2">
                    <button className="font-bold text-blue-600 border-b-2 border-blue-600">Active (Ongoing)</button>
                    <button className="text-gray-500 hover:text-black">Archived</button>
                </div>
                {schedule.length === 0 ? (
                    <div className="text-gray-500 italic mb-4">No scheduled classes returned from backend.</div>
                ) : null}
                <div className="grid grid-cols-7 gap-1">
                    {['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'].map(d => (
                        <div key={d} className="bg-gray-100 p-2 text-center font-bold text-sm">{d}</div>
                    ))}
                    {Array.from({length: 42}).map((_, i) => {
                        const date = i - firstDayOfMonth + 1;
                        const isValidDate = date > 0 && date <= daysInMonth;
                        const dayOfWeek = i % 7;
                        
                        const dayClasses = schedule.filter(c => c.dayIndex === dayOfWeek);

                        return (
                            <div key={i} className={`border min-h-[100px] p-1 ${isValidDate ? 'bg-white' : 'bg-gray-50'}`}>
                                {isValidDate && (
                                    <>
                                        <div className="text-right text-gray-500 text-sm font-semibold">{date}</div>
                                        <div className="flex flex-col gap-1 mt-1">
                                            {dayClasses.map((c, idx) => (
                                                <div key={idx} className="bg-blue-100 text-blue-800 text-xs p-1 rounded border border-blue-200">
                                                    <div className="font-bold">{c.courseCode}</div>
                                                    <div>{c.time}</div>
                                                </div>
                                            ))}
                                        </div>
                                    </>
                                )}
                            </div>
                        );
                    })}
                </div>
            </div>
        </div>
    );
}

function Grades() {
    const { addToast } = useToast();
    const [grades, setGrades] = useState([]);
    const [stats, setStats] = useState({ credits: null });
    const [loading, setLoading] = useState(true);

    React.useEffect(() => {
        api.get('/api/academic/records/student')
           .then(data => {
               if (data) {
                   setGrades(Array.isArray(data.courses) ? data.courses : []);
                   setStats({ credits: data.credits });
               } else {
                   setGrades([]);
               }
               setLoading(false);
           })
           .catch(err => {
               addToast('Failed to load grades from backend', 'error');
               setLoading(false);
           });
    }, []);

    if (loading) return <div>Loading grades from backend...</div>;

    return (
        <div>
            <h2 className="text-xl font-bold mb-4">Grades & Degree Progress</h2>
            <div className="mb-4 bg-gray-100 p-4 rounded flex justify-end">
                <span><strong>Total Credits:</strong> {stats.credits !== null ? stats.credits : 'N/A'}</span>
            </div>
            {grades.length === 0 ? (
                <div className="text-gray-500 italic mb-4">No academic records returned from backend.</div>
            ) : (
                <table className="w-full border-collapse">
                    <thead>
                        <tr className="bg-gray-200 text-left">
                            <th className="p-2 border">Course</th>
                            <th className="p-2 border">Credits</th>
                            <th className="p-2 border">Grade</th>
                        </tr>
                    </thead>
                    <tbody>
                        {grades.map((g, i) => (
                            <tr key={i} className="border-b">
                                <td className="p-2 border">{g.courseId}</td>
                                <td className="p-2 border">{g.credits}</td>
                                <td className="p-2 border">
                                    <span className={`px-2 py-1 rounded text-sm ${g.status === 'PASSED' ? 'bg-green-100 text-green-800' : 'bg-gray-100 text-gray-800'}`}>
                                        {g.grade || 'N/A'}
                                    </span>
                                </td>
                            </tr>
                        ))}
                    </tbody>
                </table>
            )}
        </div>
    );
}
