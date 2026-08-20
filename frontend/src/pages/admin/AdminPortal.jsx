import React, { useState } from 'react';
import { useToast } from '../../components/Toast';
import { BarChart, Bar, XAxis, YAxis, Tooltip, ResponsiveContainer } from 'recharts';
import { Settings, Users, BarChart3, Activity, UserPlus } from 'lucide-react';
import api from '../../api/api';

export default function AdminPortal() {
    const [activeTab, setActiveTab] = useState('manager');
    
    return (
        <div className="bg-white rounded-lg shadow min-h-[70vh] flex">
            <div className="w-64 border-r p-4 space-y-2 bg-gray-50 rounded-l-lg">
                <button onClick={() => setActiveTab('manager')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'manager' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><Settings size={18}/> Course Manager</button>
                <button onClick={() => setActiveTab('overrides')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'overrides' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><Users size={18}/> Enrollment Overrides</button>
                <button onClick={() => setActiveTab('users')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'users' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><UserPlus size={18}/> User Accounts</button>
                <button onClick={() => setActiveTab('analytics')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'analytics' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><BarChart3 size={18}/> Analytics Dashboard</button>
                <button onClick={() => setActiveTab('monitoring')} className={`w-full text-left p-3 rounded flex items-center gap-2 ${activeTab === 'monitoring' ? 'bg-blue-100 text-blue-800 font-bold' : 'hover:bg-gray-200'}`}><Activity size={18}/> System Monitoring</button>
            </div>
            <div className="flex-1 p-6 overflow-y-auto max-h-[80vh]">
                {activeTab === 'manager' && <CourseManager />}
                {activeTab === 'overrides' && <Overrides />}
                {activeTab === 'users' && <UserAccountManager />}
                {activeTab === 'analytics' && <Analytics />}
                {activeTab === 'monitoring' && <Monitoring />}
            </div>
        </div>
    );
}

function CourseManager() {
    const { addToast } = useToast();
    const [courses, setCourses] = useState([]);
    const [editing, setEditing] = useState(null);
    const [form, setForm] = useState({ courseId: '', name: '', capacity: 0 });

    React.useEffect(() => {
        fetchCourses();
    }, []);

    const fetchCourses = () => {
        api.get('/api/courses/catalog')
           .then(data => setCourses(data))
           .catch(err => addToast('Failed to fetch courses', 'error'));
    };

    const handleSubmit = (e) => {
        e.preventDefault();
        const method = editing ? api.put : api.post;
        
        method('/api/courses/manage', form)
            .then(() => {
                addToast(editing ? "Course updated" : "Course created", "success");
                setEditing(null);
                setForm({ courseId: '', name: '', capacity: 0 });
                fetchCourses();
            })
            .catch(err => addToast(err.response?.data?.message || 'Action failed', 'error'));
    };

    const handleDelete = (courseId) => {
        if (!window.confirm("Are you sure you want to delete this course?")) return;
        api.delete(`/api/courses/manage/${courseId}`)
           .then(() => {
               addToast("Course deleted", "success");
               fetchCourses();
           })
           .catch(err => addToast(err.response?.data?.message || 'Delete failed', 'error'));
    };

    return (
        <div className="space-y-8">
            <div className="max-w-lg">
                <h2 className="text-xl font-bold mb-4">{editing ? 'Edit Course' : 'Create Course Shell'}</h2>
                <form onSubmit={handleSubmit} className="space-y-4 border p-4 rounded bg-gray-50">
                    <input type="text" placeholder="Course ID (e.g. CS101)" className="w-full border p-2 rounded" required value={form.courseId} onChange={e => setForm({...form, courseId: e.target.value})} disabled={editing} />
                    <input type="text" placeholder="Course Title" className="w-full border p-2 rounded" required value={form.name} onChange={e => setForm({...form, name: e.target.value})} />
                    <input type="number" placeholder="Seat Capacity Limit" className="w-full border p-2 rounded" required value={form.capacity} onChange={e => setForm({...form, capacity: parseInt(e.target.value) || 0})} />
                    <div className="flex gap-2">
                        <button type="submit" className="bg-blue-600 hover:bg-blue-700 text-white px-4 py-2 rounded flex-1 transition-colors">{editing ? 'Update Course' : 'Create Course Shell'}</button>
                        {editing && <button type="button" onClick={() => { setEditing(null); setForm({ courseId: '', name: '', capacity: 0 }); }} className="bg-gray-400 hover:bg-gray-500 text-white px-4 py-2 rounded transition-colors">Cancel</button>}
                    </div>
                </form>
            </div>

            <div>
                <h3 className="font-bold mb-2">Existing Courses</h3>
                <table className="w-full text-left border-collapse text-sm">
                    <thead><tr className="bg-gray-100"><th className="p-2 border">ID</th><th className="p-2 border">Title</th><th className="p-2 border">Capacity</th><th className="p-2 border text-right">Actions</th></tr></thead>
                    <tbody>
                        {courses.map(c => (
                            <tr key={c.courseId} className="hover:bg-gray-50">
                                <td className="p-2 border font-medium text-gray-900">{c.courseId}</td>
                                <td className="p-2 border">{c.name}</td>
                                <td className="p-2 border">{c.capacity}</td>
                                <td className="p-2 border text-right space-x-2">
                                    <button onClick={() => { setEditing(true); setForm({ courseId: c.courseId, name: c.name, capacity: c.capacity }); }} className="bg-blue-100 text-blue-700 hover:bg-blue-200 px-3 py-1 rounded text-xs font-semibold transition-colors">Edit</button>
                                    <button onClick={() => handleDelete(c.courseId)} className="bg-red-100 text-red-700 hover:bg-red-200 px-3 py-1 rounded text-xs font-semibold transition-colors">Delete</button>
                                </td>
                            </tr>
                        ))}
                    </tbody>
                </table>
            </div>
        </div>
    );
}

function Overrides() {
    const { addToast } = useToast();
    const [form, setForm] = useState({ studentId: '', courseId: '' });

    const handleSubmit = (e) => {
        e.preventDefault();
        api.post('/api/enrollment/override', form)
           .then(() => {
               addToast("Student force-enrolled bypassing capacity", "success");
               setForm({ studentId: '', courseId: '' });
           })
           .catch(err => addToast(err.response?.data?.message || 'Override failed', 'error'));
    };

    return (
        <div className="max-w-lg">
            <h2 className="text-xl font-bold mb-4">Enrollment Overrides (Admin Bypass)</h2>
            <form onSubmit={handleSubmit} className="space-y-4 border p-4 rounded bg-red-50 border-red-200">
                <input type="text" placeholder="Student ID" className="w-full border p-2 rounded" required value={form.studentId} onChange={e => setForm({...form, studentId: e.target.value})} />
                <input type="text" placeholder="Course ID (Full/Waitlisted)" className="w-full border p-2 rounded" required value={form.courseId} onChange={e => setForm({...form, courseId: e.target.value})} />
                <button className="bg-red-600 text-white px-4 py-2 rounded w-full">Force Enroll</button>
            </form>
        </div>
    );
}

function UserAccountManager() {
    const { addToast } = useToast();
    const [form, setForm] = useState({ role: 'Student', id: '', name: '', email: '', password: '', department: '' });

    const handleSubmit = async (e) => {
        e.preventDefault();
        try {
            // 1. Register credentials
            await api.post('/api/auth/register', { userId: form.id, password: form.password, role: form.role, status: 'ACTIVE' });
            
            // 2. Create profile
            if (form.role === 'Student') {
                await api.post('/api/users/student', { studentId: form.id, name: form.name, email: form.email });
            } else {
                await api.post('/api/users/faculty', { memberId: form.id, name: form.name, email: form.email, department: form.department });
            }
            
            addToast(`${form.role} account created successfully`, 'success');
            setForm({ role: 'Student', id: '', name: '', email: '', password: '', department: '' });
        } catch (err) {
            addToast(err.response?.data?.message || 'Failed to create user', 'error');
        }
    };

    return (
        <div className="max-w-lg">
            <h2 className="text-xl font-bold mb-4">Create User Account</h2>
            <form onSubmit={handleSubmit} className="space-y-4 border p-4 rounded bg-gray-50">
                <select className="w-full border p-2 rounded bg-white" value={form.role} onChange={e => setForm({...form, role: e.target.value})}>
                    <option value="Student">Student</option>
                    <option value="Faculty">Faculty</option>
                </select>
                <input type="text" placeholder="User ID" className="w-full border p-2 rounded" required value={form.id} onChange={e => setForm({...form, id: e.target.value})} />
                <input type="text" placeholder="Full Name" className="w-full border p-2 rounded" required value={form.name} onChange={e => setForm({...form, name: e.target.value})} />
                <input type="email" placeholder="Email Address" className="w-full border p-2 rounded" required value={form.email} onChange={e => setForm({...form, email: e.target.value})} />
                <input type="text" placeholder="Initial Password" className="w-full border p-2 rounded" required value={form.password} onChange={e => setForm({...form, password: e.target.value})} />
                {form.role === 'Faculty' && (
                    <input type="text" placeholder="Department" className="w-full border p-2 rounded" required value={form.department} onChange={e => setForm({...form, department: e.target.value})} />
                )}
                <button type="submit" className="bg-blue-600 text-white px-4 py-2 rounded w-full">Create Account</button>
            </form>
        </div>
    );
}

function Analytics() {
    const { addToast } = useToast();
    const [stats, setStats] = useState(null);

    React.useEffect(() => {
        // Fetch from analytics service
        api.get('/api/analytics/dashboard')
           .then(data => setStats(data))
           .catch(err => addToast('Failed to load analytics', 'error'));
    }, []);

    if (!stats) return <div className="text-gray-500 italic">No analytics data returned from backend.</div>;

    return (
        <div>
            <h2 className="text-xl font-bold mb-6">Analytics & Reporting Dashboard</h2>
            <div className="grid grid-cols-2 gap-6 mb-6">
                <div className="border p-4 rounded shadow-sm">
                    <h3 className="font-bold mb-2 text-sm text-gray-500 uppercase tracking-wider">Department Enrollment Statistics</h3>
                    <div className="h-48 mt-4">
                        <ResponsiveContainer width="100%" height="100%">
                            <BarChart data={stats.departments || []}>
                                <XAxis dataKey="dept" />
                                <YAxis />
                                <Tooltip />
                                <Bar dataKey="enrolled" fill="#2563eb" radius={[4,4,0,0]} />
                            </BarChart>
                        </ResponsiveContainer>
                    </div>
                </div>
                <div className="border p-4 rounded shadow-sm">
                    <h3 className="font-bold mb-2 text-sm text-gray-500 uppercase tracking-wider">Course Popularity Ranking</h3>
                    <ol className="list-decimal list-inside space-y-2 mt-4 text-sm">
                        {(stats.popularCourses || []).map((c, i) => (
                            <li key={i} className={i === 0 ? "font-bold text-blue-800 bg-blue-50 p-2 rounded" : "bg-gray-50 p-2 rounded"}>
                                {c.name} ({c.enrolled} enrolled)
                            </li>
                        ))}
                    </ol>
                </div>
            </div>
            <div className="border p-4 rounded shadow-sm">
                <h3 className="font-bold mb-2 text-sm text-gray-500 uppercase tracking-wider">Faculty Workload Table</h3>
                <table className="w-full text-left border-collapse mt-4 text-sm">
                    <thead><tr className="bg-gray-100"><th className="p-2 border">Lecturer</th><th className="p-2 border">Courses Taught</th><th className="p-2 border">Total Student Load</th></tr></thead>
                    <tbody>
                        {(stats.facultyLoad || []).map((f, i) => (
                            <tr key={i}>
                                <td className="p-2 border">{f.lecturer}</td>
                                <td className="p-2 border">{f.courses}</td>
                                <td className="p-2 border font-bold">{f.load}</td>
                            </tr>
                        ))}
                    </tbody>
                </table>
            </div>
        </div>
    );
}

function Monitoring() {
    const { addToast } = useToast();
    const [logs, setLogs] = useState([]);
    const [status, setStatus] = useState({});

    React.useEffect(() => {
        api.get('/api/monitoring/status')
           .then(data => {
               if (data) {
                   setStatus(data.services || {});
                   setLogs(data.logs || []);
               }
           })
           .catch(err => addToast('Failed to load system status', 'error'));
    }, []);

    return (
        <div>
            <h2 className="text-xl font-bold mb-4 flex items-center gap-2"><Activity className="text-red-500"/> Live System Monitoring</h2>
            <div className="grid grid-cols-2 gap-6">
                <div>
                    <h3 className="font-bold bg-gray-100 p-2 rounded">Microservice Heartbeats</h3>
                    {Object.keys(status).length === 0 ? (
                        <div className="p-2 text-gray-500 italic">No heartbeat data from backend.</div>
                    ) : (
                        <table className="w-full text-sm mt-2 border">
                            <tbody>
                                {Object.entries(status).map(([service, state]) => (
                                    <tr key={service} className="border-b">
                                        <td className="p-2">{service}</td>
                                        <td className={`p-2 font-bold ${state === 'ONLINE' ? 'text-green-600' : 'text-red-600'}`}>{state}</td>
                                    </tr>
                                ))}
                            </tbody>
                        </table>
                    )}
                </div>
                <div>
                    <h3 className="font-bold bg-red-100 p-2 rounded text-red-800">System Error Logs</h3>
                    <div className="bg-black text-green-400 p-4 h-48 overflow-y-auto font-mono text-xs rounded mt-2">
                        {logs.length === 0 ? <p className="italic text-gray-500">No logs returned.</p> : null}
                        {logs.map((log, i) => (
                            <p key={i} className={log.includes('ERROR') ? 'text-red-500' : ''}>{log}</p>
                        ))}
                    </div>
                </div>
            </div>
        </div>
    );
}
